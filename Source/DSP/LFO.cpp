#include "DSP/LFO.h"

namespace vs
{

void LFO::prepare (double newSampleRate, int updateIntervalSamples) noexcept
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    updateInterval = juce::jmax (1, updateIntervalSamples);
    blocksPerSecond = sampleRate / (double) updateInterval;

    reset (false, 0xA5A51234u);
    setSettings (settings);
}

void LFO::reset (bool randomisePhase, std::uint32_t seed) noexcept
{
    rng.setSeed (seed);
    phase = randomisePhase ? (double) rng.nextUnipolar() : 0.0;
    value = 0.0f;
    delayCounter = 0;
    fadeGain = 1.0f;
    randomCurrent = rng.next();
    randomNext = rng.next();
}

void LFO::setSettings (const LfoSettings& newSettings) noexcept
{
    settings = newSettings;

    increment = juce::jlimit (0.0, 0.49, settings.frequencyHz / blocksPerSecond);
    delayBlocks = (int) (0.001 * (double) settings.delayMs * blocksPerSecond);
}

void LFO::noteOn() noexcept
{
    if (settings.keySync)
    {
        phase = 0.0;
        randomCurrent = rng.next();
        randomNext = rng.next();
    }

    delayCounter = 0;
    fadeGain = delayBlocks > 0 ? 0.0f : 1.0f;
}

float LFO::waveValue (double ph) noexcept
{
    switch (settings.wave)
    {
        case LfoWave::sine:     return dsp::sineFromPhase (ph);
        case LfoWave::triangle: return (float) (ph < 0.5 ? (4.0 * ph - 1.0) : (3.0 - 4.0 * ph));
        case LfoWave::sawUp:    return (float) (2.0 * ph - 1.0);
        case LfoWave::sawDown:  return (float) (1.0 - 2.0 * ph);
        case LfoWave::square:   return ph < 0.5 ? 1.0f : -1.0f;

        case LfoWave::randomStep:
            return randomCurrent;

        case LfoWave::randomSmooth:
        {
            // Cosine interpolation between the two random targets reads as a
            // drifting control voltage rather than a ramp.
            const float t = 0.5f - 0.5f * dsp::fastSin ((float) ((ph - 0.5) * dsp::kPi));
            return randomCurrent + (randomNext - randomCurrent) * t;
        }

        case LfoWave::numWaves:
        default:
            return 0.0f;
    }
}

float LFO::process() noexcept
{
    phase += increment;

    if (phase >= 1.0)
    {
        phase -= std::floor (phase);

        // A completed cycle picks the next random target.
        randomCurrent = randomNext;
        randomNext = rng.next();
    }

    if (delayCounter < delayBlocks)
    {
        ++delayCounter;
        fadeGain = 0.0f;
    }
    else if (fadeGain < 1.0f)
    {
        // ~20 ms fade so the LFO does not punch in.
        fadeGain = juce::jmin (1.0f, fadeGain + (float) (1.0 / (0.02 * blocksPerSecond)));
    }

    value = waveValue (phase) * fadeGain;
    return value;
}

} // namespace vs
