#include "DSP/Voice.h"

namespace vs
{

namespace
{
    /** Modulation scaling, all applied to a -1..1 source times a -1..1 amount.

        Pitch        1.0 == 12 semitones, so a few percent gives vibrato.
        Cutoff       1.0 == 5 octaves, which covers the whole filter range.
        Everything else is additive on its own 0..1 or -1..1 parameter. */
    constexpr double kPitchModSemitones = 12.0;
    constexpr double kCutoffModOctaves  = 5.0;
    constexpr double kLfoRateModOctaves = 2.0;

    /** Constant-power pan from a -1..1 position. */
    inline void panGains (float pan, float& outL, float& outR) noexcept
    {
        const float angle = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f)
                              * 0.25f * juce::MathConstants<float>::pi;
        outL = std::cos (angle);
        outR = std::sin (angle);
    }

    inline ModDest oscDest (ModDest first, int index) noexcept
    {
        return (ModDest) ((int) first + index);
    }
}

void Voice::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    blocksPerSecond = sampleRate / (double) kControlBlockSize;

    for (auto& osc : oscillators)
        osc.prepare (sampleRate);

    for (auto& slot : filters)
        for (auto& channel : slot)
            channel.prepare (sampleRate);

    ampEnv.prepare (sampleRate);
    filterEnv.prepare (sampleRate);
    modEnv.prepare (sampleRate);
    lfo1.prepare (sampleRate, kControlBlockSize);

    dcL.prepare (sampleRate);
    dcR.prepare (sampleRate);

    ampGainSmoother.prepare (sampleRate, 2.0f);
    balanceSmoother.prepare (sampleRate, 8.0f);

    reset();
}

void Voice::reset() noexcept
{
    active = false;
    currentNote = targetNote = (double) noteNumber;
    lfo1RateMod = 0.0f;

    for (auto& osc : oscillators)
        osc.reset (true, 0x1234567u);

    for (auto& slot : filters)
        for (auto& channel : slot)
            channel.reset();

    ampEnv.reset();
    filterEnv.reset();
    modEnv.reset();
    lfo1.reset();

    dcL.prepare (sampleRate);
    dcR.prepare (sampleRate);

    ampGainSmoother.snapTo (0.0f);
    balanceSmoother.snapTo (0.5f);
}

void Voice::startNote (int midiNote, float vel, double glideFromNote,
                       std::uint64_t order) noexcept
{
    const bool wasIdle = ! active;

    noteNumber = juce::jlimit (0, 127, midiNote);
    velocity = juce::jlimit (0.0f, 1.0f, vel);
    targetNote = (double) noteNumber;
    startOrder = order;
    voiceAftertouch = 0.0f;

    if (glideFromNote >= 0.0)
        currentNote = glideFromNote;
    else if (wasIdle)
        currentNote = (double) noteNumber;
    // else: keep the note we are gliding from

    ++seedCounter;
    noteRandom = 0.0f;

    if (wasIdle)
    {
        // Fresh voice: start from a clean, decorrelated state.
        for (int i = 0; i < kNumOscillators; ++i)
            oscillators[(size_t) i].reset (true, seedCounter * 2654435761u
                                                  + (std::uint32_t) (i * 40503)
                                                  + (std::uint32_t) noteNumber);

        for (auto& slot : filters)
            for (auto& channel : slot)
                channel.reset();

        dcL.prepare (sampleRate);
        dcR.prepare (sampleRate);
        ampGainSmoother.snapTo (0.0f);
    }

    // One random value per note, held for the life of the note.
    dsp::WhiteNoise noteRng { seedCounter * 2246822519u + (std::uint32_t) noteNumber };
    noteRandom = noteRng.next();

    ampEnv.noteOn();
    filterEnv.noteOn();
    modEnv.noteOn();
    lfo1.noteOn();

    active = true;
}

void Voice::stopNote() noexcept
{
    ampEnv.noteOff();
    filterEnv.noteOff();
    modEnv.noteOff();
}

void Voice::steal() noexcept
{
    ampEnv.fastRelease();
    filterEnv.noteOff();
    modEnv.noteOff();
}

void Voice::updateControlBlock (const GlobalParamSnapshot& g, const SharedModValues& shared,
                                const ModMatrix& matrix) noexcept
{
    ampEnv.setSettings (g.ampEnv);
    filterEnv.setSettings (g.filterEnv);
    modEnv.setSettings (g.modEnv);

    // --- glide ---------------------------------------------------------
    const float glideMs = g.glideMode == GlideMode::off ? 0.0f : g.glideTimeMs;

    if (glideMs <= 0.01f)
    {
        currentNote = targetNote;
    }
    else
    {
        const double coeff = 1.0 - std::exp (-1.0 / (0.001 * (double) glideMs * blocksPerSecond));
        currentNote += coeff * (targetNote - currentNote);
    }

    // --- per-voice LFO -------------------------------------------------
    LfoSettings lfo1Settings = g.lfo1;
    lfo1Settings.frequencyHz *= std::exp2 ((double) lfo1RateMod * kLfoRateModOctaves);
    lfo1.setSettings (lfo1Settings);
    const float lfo1Value = lfo1.process();

    // --- modulation sources --------------------------------------------
    ModSourceValues src;
    src.clear();
    src[ModSource::lfo1]        = lfo1Value;
    src[ModSource::lfo2]        = shared.lfo2;
    src[ModSource::modEnv]      = modEnv.current();
    src[ModSource::filterEnv]   = filterEnv.current();
    src[ModSource::ampEnv]      = ampEnv.current();
    src[ModSource::velocity]    = velocity;
    src[ModSource::keyTrack]    = juce::jlimit (-1.0f, 1.0f, (float) ((currentNote - 60.0) / 24.0));
    src[ModSource::modWheel]    = shared.modWheel;
    src[ModSource::pitchBend]   = shared.pitchBend;
    src[ModSource::aftertouch]  = juce::jmax (shared.aftertouch, voiceAftertouch);
    src[ModSource::expression]  = shared.expression;
    src[ModSource::seqCurve]    = shared.seqCurve;
    src[ModSource::seqVelocity] = shared.seqVelocity;
    src[ModSource::noteRandom]  = noteRandom;

    ModDestValues dst;
    dst.clear();
    matrix.apply (src, dst);

    lfo1RateMod = dst[ModDest::lfo1Rate];

    // --- oscillators ---------------------------------------------------
    const double bendSemitones = (double) shared.pitchBend * (double) g.bendRange;
    const float globalPanMod = dst[ModDest::pan];

    for (int i = 0; i < kNumOscillators; ++i)
    {
        const auto& p = g.osc[(size_t) i];
        auto& s = oscSettings[(size_t) i];

        s.enabled = p.enabled;
        s.type = p.type;
        s.wave = p.wave;

        const double baseNote = p.keyTrack ? currentNote : 60.0;
        const double note = baseNote
                          + (double) (p.octave * 12 + p.semi)
                          + (double) p.fineCents / 100.0
                          + bendSemitones
                          + (double) dst[oscDest (ModDest::osc1Pitch, i)] * kPitchModSemitones;

        s.frequency = dsp::noteToHz (juce::jlimit (-36.0, 150.0, note));
        s.shape     = juce::jlimit (0.0f, 1.0f, p.shape + dst[oscDest (ModDest::osc1Shape, i)]);
        s.modAmount = juce::jlimit (0.0f, 1.0f, p.modAmount + dst[oscDest (ModDest::osc1Mod, i)]);
        s.sync      = juce::jlimit (0.0f, 1.0f, p.sync + dst[oscDest (ModDest::osc1Sync, i)]);

        // Squaring the level gives a more usable taper than a straight fader.
        const float level = juce::jlimit (0.0f, 1.4f, p.level + dst[oscDest (ModDest::osc1Level, i)]);
        oscGain[(size_t) i] = level * level;

        panGains (p.pan + globalPanMod, oscPanL[(size_t) i], oscPanR[(size_t) i]);
    }

    // --- filters -------------------------------------------------------
    parallelRouting = g.routing == FilterRouting::parallel;
    filterBalance = juce::jlimit (0.0f, 1.0f, g.filterBalance + dst[ModDest::filterBalance]);

    const float filterEnvValue = filterEnv.current();

    for (int f = 0; f < kNumFilters; ++f)
    {
        const auto& p = g.filter[(size_t) f];

        const ModDest cutoffDest = f == 0 ? ModDest::filter1Cutoff : ModDest::filter2Cutoff;
        const ModDest resoDest   = f == 0 ? ModDest::filter1Res    : ModDest::filter2Res;
        const ModDest driveDest  = f == 0 ? ModDest::filter1Drive  : ModDest::filter2Drive;

        const double octaves = (double) dst[cutoffDest] * kCutoffModOctaves
                             + (double) p.envAmount * (double) filterEnvValue * kCutoffModOctaves
                             + (double) p.keyTrack * (currentNote - 60.0) / 12.0;

        FilterSettings fs;
        fs.enabled   = p.enabled;
        fs.type      = p.type;
        fs.cutoffHz  = (float) juce::jlimit (10.0, 22000.0,
                                             (double) p.cutoffHz * std::exp2 (octaves));
        fs.resonance = juce::jlimit (0.0f, 1.0f, p.resonance + dst[resoDest]);
        fs.drive     = juce::jlimit (0.0f, 1.0f, p.drive + dst[driveDest]);

        filters[(size_t) f][0].setSettings (fs);
        filters[(size_t) f][1].setSettings (fs);
    }

    // --- amplitude and shaper ------------------------------------------
    velocityGain = 1.0f - g.velSensAmp + g.velSensAmp * velocity;
    modAmpGain = juce::jlimit (0.0f, 2.0f, 1.0f + dst[ModDest::ampLevel]);

    shaperActive = g.shaperOn;
    shaperDriveGain = 1.0f + g.shaperDrive * 9.0f;
    shaperOutputGain = 1.0f / (1.0f + g.shaperDrive * 4.0f);
}

void Voice::render (const GlobalParamSnapshot& g, const SharedModValues& shared,
                    const ModMatrix& matrix,
                    float* left, float* right, int startSample, int numSamples)
{
    if (! active)
        return;

    int position = startSample;
    int remaining = numSamples;

    while (remaining > 0)
    {
        const int n = juce::jmin (remaining, kControlBlockSize);
        updateControlBlock (g, shared, matrix);

        for (int i = 0; i < n; ++i)
        {
            const float ampLevel = ampEnv.process();
            filterEnv.process();
            modEnv.process();

            float l = 0.0f;
            float r = 0.0f;

            for (int o = 0; o < kNumOscillators; ++o)
            {
                if (! oscSettings[(size_t) o].enabled)
                    continue;

                const float v = oscillators[(size_t) o].process (oscSettings[(size_t) o])
                                  * oscGain[(size_t) o];
                l += v * oscPanL[(size_t) o];
                r += v * oscPanR[(size_t) o];
            }

            const float balance = balanceSmoother.process (filterBalance);

            if (parallelRouting)
            {
                const float l1 = filters[0][0].process (l);
                const float l2 = filters[1][0].process (l);
                const float r1 = filters[0][1].process (r);
                const float r2 = filters[1][1].process (r);

                l = l1 * (1.0f - balance) + l2 * balance;
                r = r1 * (1.0f - balance) + r2 * balance;
            }
            else
            {
                l = filters[1][0].process (filters[0][0].process (l));
                r = filters[1][1].process (filters[0][1].process (r));
            }

            if (shaperActive)
            {
                l = dsp::fastTanh (l * shaperDriveGain) * shaperOutputGain;
                r = dsp::fastTanh (r * shaperDriveGain) * shaperOutputGain;
            }

            // Saturating filters and shapers both leak DC; remove it once here.
            l = dcL.process (l);
            r = dcR.process (r);

            const float gain = ampGainSmoother.process (velocityGain * modAmpGain) * ampLevel;

            left[position + i]  += l * gain;
            right[position + i] += r * gain;
        }

        position += n;
        remaining -= n;

        if (! ampEnv.isActive())
        {
            active = false;
            break;
        }
    }
}

} // namespace vs
