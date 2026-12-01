#include "DSP/Envelope.h"

namespace vs
{

void Envelope::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    needsRecalc = true;
    reset();
}

void Envelope::reset() noexcept
{
    currentStage = Stage::idle;
    output = 0.0f;
    fastReleaseActive = false;
}

float Envelope::coefficientFor (float rateInSamples, float targetRatio) noexcept
{
    if (rateInSamples <= 0.0f)
        return 0.0f;   // instant

    return std::exp (-std::log ((1.0f + targetRatio) / targetRatio) / rateInSamples);
}

void Envelope::setSettings (const EnvelopeSettings& newSettings) noexcept
{
    if (! juce::approximatelyEqual (newSettings.attackMs,  settings.attackMs)
        || ! juce::approximatelyEqual (newSettings.decayMs,   settings.decayMs)
        || ! juce::approximatelyEqual (newSettings.sustain,   settings.sustain)
        || ! juce::approximatelyEqual (newSettings.releaseMs, settings.releaseMs))
    {
        settings = newSettings;
        needsRecalc = true;
    }

    if (needsRecalc)
        recalculate();
}

void Envelope::recalculate() noexcept
{
    const auto toSamples = [this] (float ms)
    {
        return juce::jmax (1.0f, (float) (0.001 * (double) ms * sampleRate));
    };

    sustainLevel = juce::jlimit (0.0f, 1.0f, settings.sustain);

    attackCoef = coefficientFor (toSamples (settings.attackMs), kAttackRatio);
    attackBase = (1.0f + kAttackRatio) * (1.0f - attackCoef);

    decayCoef = coefficientFor (toSamples (settings.decayMs), kDecayRatio);
    decayBase = (sustainLevel - kDecayRatio) * (1.0f - decayCoef);

    // While a stolen voice is fading out, its shortened release must survive
    // the per-block parameter refresh.
    if (! fastReleaseActive)
    {
        releaseCoef = coefficientFor (toSamples (settings.releaseMs), kDecayRatio);
        releaseBase = -kDecayRatio * (1.0f - releaseCoef);
    }

    needsRecalc = false;
}

void Envelope::noteOn() noexcept
{
    // Clearing the flag first lets recalculate() put the real release back.
    fastReleaseActive = false;
    recalculate();

    // Retriggering from the current level avoids a click on legato playing.
    currentStage = Stage::attack;
}

void Envelope::noteOff() noexcept
{
    if (currentStage != Stage::idle)
        currentStage = Stage::release;
}

void Envelope::fastRelease (float milliseconds) noexcept
{
    const float rate = juce::jmax (1.0f, (float) (0.001 * (double) milliseconds * sampleRate));
    releaseCoef = coefficientFor (rate, kDecayRatio);
    releaseBase = -kDecayRatio * (1.0f - releaseCoef);
    fastReleaseActive = true;
    currentStage = Stage::release;
}

float Envelope::process() noexcept
{
    switch (currentStage)
    {
        case Stage::idle:
            break;

        case Stage::attack:
            output = attackBase + output * attackCoef;
            if (output >= 1.0f)
            {
                output = 1.0f;
                currentStage = Stage::decay;
            }
            break;

        case Stage::decay:
            output = decayBase + output * decayCoef;
            if (output <= sustainLevel)
            {
                output = sustainLevel;
                // A zero sustain means the note is over, not held silently.
                currentStage = sustainLevel <= 0.0f ? Stage::idle : Stage::sustain;
            }
            break;

        case Stage::sustain:
            // Follow live edits of the sustain knob instead of jumping.
            output += 0.0005f * (sustainLevel - output);
            break;

        case Stage::release:
            output = releaseBase + output * releaseCoef;
            if (output <= 0.0f)
            {
                output = 0.0f;
                currentStage = Stage::idle;
            }
            break;
    }

    return output;
}

} // namespace vs
