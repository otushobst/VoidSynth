#include "DSP/Oscillator.h"

namespace vs
{

namespace
{
    /** Relative detune positions of the Multi Osc stack. Deliberately uneven so
        the stack beats irregularly instead of producing a single flange. */
    constexpr float kMultiSpread[] = { -1.0f, -0.61f, -0.27f, 0.0f, 0.33f, 0.66f, 1.0f };
    constexpr double kMultiMaxCents = 55.0;

    /** FM modulator ratios, quantised so the knob lands on musical intervals. */
    constexpr float kFmRatios[] = { 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f,
                                    5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 12.0f, 16.0f };
    constexpr int kNumFmRatios = (int) (sizeof (kFmRatios) / sizeof (kFmRatios[0]));

    /** Phase increment is clamped below Nyquist so nothing can run backwards. */
    inline double safeIncrement (double frequency, double invSampleRate) noexcept
    {
        return juce::jlimit (0.0, 0.49, std::abs (frequency) * invSampleRate);
    }
}

void Oscillator::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    invSampleRate = 1.0 / sampleRate;

    // The triangle integrator needs a ~5 Hz highpass to stay centred.
    triLeak = (float) (dsp::kTwoPi * 5.0 / sampleRate);

    reset (true, 0x5EED1234u);
}

void Oscillator::reset (bool randomise, std::uint32_t seed) noexcept
{
    rng.setSeed (seed);

    phase = 0.0;
    subPhase = 0.0;
    masterPhase = 0.0;
    fmModPhase = 0.0;
    triState = 0.0f;
    pendingSyncBlep = 0.0f;

    for (int i = 0; i < kMultiVoices; ++i)
    {
        multiPhase[(size_t) i] = randomise ? (double) rng.nextUnipolar()
                                           : (double) i / (double) kMultiVoices;
        multiTri[(size_t) i] = 0.0f;
    }

    noiseHoldPhase = 1.0f;
    noiseHoldValue = 0.0f;
    pink0 = pink1 = pink2 = 0.0f;
}

float Oscillator::naiveWaveValue (OscWave wave, double ph, float pulseWidth) noexcept
{
    switch (wave)
    {
        case OscWave::sine:
            return dsp::sineFromPhase (ph);

        case OscWave::saw:
            return (float) (2.0 * ph - 1.0);

        case OscWave::square:
            return ph < 0.5 ? 1.0f : -1.0f;

        case OscWave::pulse:
        {
            const double width = juce::jlimit (0.03, 0.97, (double) pulseWidth);
            return (ph < width ? 1.0f : -1.0f) - (float) (2.0 * width - 1.0);
        }

        case OscWave::triangle:
            // The triangle comes out of an integrator, so a phase reset moves
            // its slope, not its value: there is no step to measure here.
            return 0.0f;

        case OscWave::numWaves:
        default:
            return 0.0f;
    }
}

float Oscillator::renderWave (OscWave wave, double ph, double dt,
                              float pulseWidth, float& tri, bool correctWrap) noexcept
{
    // On the sample after a sync reset the phase is small, which looks exactly
    // like a fresh wrap; the ordinary correction has to stand down there.
    const auto wrapBlep = [correctWrap] (double t, double increment)
    {
        return correctWrap ? dsp::polyBlep (t, increment)
                           : dsp::polyBlepWithoutLeadingStep (t, increment);
    };

    switch (wave)
    {
        case OscWave::sine:
            return dsp::sineFromPhase (ph);

        case OscWave::saw:
        {
            float v = (float) (2.0 * ph - 1.0);
            v -= wrapBlep (ph, dt);
            return v;
        }

        case OscWave::square:
        case OscWave::pulse:
        {
            const double width = wave == OscWave::square
                                   ? 0.5
                                   : juce::jlimit (0.03, 0.97, (double) pulseWidth);

            float v = ph < width ? 1.0f : -1.0f;
            v += wrapBlep (ph, dt);
            v -= dsp::polyBlep (dsp::wrapPhase (ph - width), dt);
            v -= (float) (2.0 * width - 1.0);   // duty cycle would otherwise add DC
            return v;
        }

        case OscWave::triangle:
        {
            // Integrating a band-limited square is cheaper and cleaner than
            // correcting a naive triangle's two slope discontinuities.
            float sq = ph < 0.5 ? 1.0f : -1.0f;
            sq += wrapBlep (ph, dt);
            sq -= dsp::polyBlep (dsp::wrapPhase (ph - 0.5), dt);

            tri += (float) (4.0 * dt) * sq;
            tri -= triLeak * tri;
            return tri;
        }

        case OscWave::numWaves:
        default:
            return 0.0f;
    }
}

float Oscillator::renderFree (const OscSettings& s, double dt) noexcept
{
    phase = dsp::wrapPhase (phase + dt);

    // Keep the master in step even while unused, so switching sync on does not
    // jump to a stale reset point.
    masterPhase = phase;

    return renderWave (s.wave, phase, dt, s.shape, triState);
}

float Oscillator::renderSynced (const OscSettings& s, double dt) noexcept
{
    const double requestedDt = dt * (1.0 + (double) s.sync * 7.0);
    const double slaveDt = juce::jmin (0.49, requestedDt);
    const double ratio = slaveDt / juce::jmax (1.0e-12, dt);

    masterPhase += dt;
    const bool reset = masterPhase >= 1.0;

    if (reset)
    {
        masterPhase -= std::floor (masterPhase);

        // The slave restarts at the master's zero crossing, which happened
        // part-way through this sample, then runs on to the sample instant.
        phase = dsp::wrapPhase (masterPhase * ratio);
    }
    else
    {
        phase = dsp::wrapPhase (phase + slaveDt);
    }

    float v = renderWave (s.wave, phase, slaveDt, s.shape, triState, ! reset)
                + pendingSyncBlep;
    pendingSyncBlep = 0.0f;

    // Look one sample ahead. If the master wraps during the next step we can
    // already measure the step it will cause, and spread the two-point BLEP
    // residual over this sample and the next — which is what keeps hard sync
    // band-limited without buffering the output.
    if (masterPhase + dt >= 1.0 && s.wave != OscWave::triangle)
    {
        const double u = juce::jlimit (0.0, 1.0,
                                       (1.0 - masterPhase) / juce::jmax (1.0e-12, dt));

        // The slave phase at the instant of the reset, folded into (0, 1]
        // rather than [0, 1): we need the waveform's limit from the left, and
        // wrapping an exact 1.0 down to 0.0 would read the step as zero.
        const double raw = phase + u * slaveDt;
        const double phaseAtReset = raw - std::ceil (raw) + 1.0;

        const float before = naiveWaveValue (s.wave, phaseAtReset, s.shape);
        const float after  = naiveWaveValue (s.wave, 0.0, s.shape);
        const float halfStep = 0.5f * (after - before);

        v += halfStep * (float) ((1.0 - u) * (1.0 - u));
        pendingSyncBlep = -halfStep * (float) (u * u);
    }

    return v;
}

float Oscillator::renderSub (double dt, float amount) noexcept
{
    // Sub oscillator: square, one octave down.
    const double subDt = dt * 0.5;
    subPhase = dsp::wrapPhase (subPhase + subDt);

    float sub = subPhase < 0.5 ? 1.0f : -1.0f;
    sub += dsp::polyBlep (subPhase, subDt);
    sub -= dsp::polyBlep (dsp::wrapPhase (subPhase - 0.5), subDt);

    return sub * amount;
}

float Oscillator::renderAnalog (const OscSettings& s) noexcept
{
    const double dt = safeIncrement (s.frequency, invSampleRate);

    float v = s.sync > 1.0e-4f ? renderSynced (s, dt)
                               : renderFree (s, dt);

    if (s.modAmount > 1.0e-4f)
        v = (v + renderSub (dt, s.modAmount)) / (1.0f + 0.7f * s.modAmount);

    return v;
}

float Oscillator::renderMulti (const OscSettings& s) noexcept
{
    const float stackMix = s.modAmount;             // 0 = centre only, 1 = full stack
    float centre = 0.0f;
    float sides = 0.0f;

    for (int i = 0; i < kMultiVoices; ++i)
    {
        const bool isCentre = (i == 3);

        if (! isCentre && stackMix <= 1.0e-4f)
            continue;                               // nothing to render yet

        const double cents = (double) kMultiSpread[i] * (double) s.shape * kMultiMaxCents;
        const double freq = s.frequency * dsp::semitonesToRatio (cents / 100.0);
        const double dt = safeIncrement (freq, invSampleRate);

        auto& ph = multiPhase[(size_t) i];
        ph = dsp::wrapPhase (ph + dt);

        const float v = renderWave (s.wave, ph, dt, s.shape, multiTri[(size_t) i]);

        if (isCentre)
            centre = v;
        else
            sides += v;
    }

    // Power normalisation: the detuned copies are effectively uncorrelated.
    const float norm = 1.0f / std::sqrt (1.0f + 6.0f * stackMix * stackMix);
    return (centre + sides * stackMix) * norm;
}

float Oscillator::renderFM (const OscSettings& s) noexcept
{
    const int ratioIndex = juce::jlimit (0, kNumFmRatios - 1,
                                         juce::roundToInt (s.shape * (kNumFmRatios - 1)));
    const float ratio = kFmRatios[ratioIndex];

    const double modDt = safeIncrement (s.frequency * (double) ratio, invSampleRate);
    fmModPhase = dsp::wrapPhase (fmModPhase + modDt);
    const float modulator = dsp::sineFromPhase (fmModPhase);

    // modAmount maps to up to 8 radians of phase deviation.
    const double deviation = (double) modulator * (double) s.modAmount * 8.0 / dsp::kTwoPi;

    const double dt = safeIncrement (s.frequency, invSampleRate);
    phase = dsp::wrapPhase (phase + dt);

    return dsp::sineFromPhase (phase + deviation);
}

float Oscillator::renderNoise (const OscSettings& s) noexcept
{
    // Density thins the stream out by sample-and-hold, from every sample down
    // to roughly every 50th.
    const float holdRate = 1.0f - s.modAmount * 0.98f;
    noiseHoldPhase += holdRate;

    if (noiseHoldPhase >= 1.0f)
    {
        noiseHoldPhase -= std::floor (noiseHoldPhase);
        noiseHoldValue = rng.next();
    }

    const float white = noiseHoldValue;

    // Kellet's economy pink filter; "colour" crossfades pink -> white.
    pink0 = 0.99765f * pink0 + white * 0.0990460f;
    pink1 = 0.96300f * pink1 + white * 0.2965164f;
    pink2 = 0.57000f * pink2 + white * 1.0526913f;
    const float pink = (pink0 + pink1 + pink2 + white * 0.1848f) * 0.22f;

    return juce::jlimit (-1.5f, 1.5f, pink + (white - pink) * s.shape);
}

float Oscillator::process (const OscSettings& s) noexcept
{
    if (! s.enabled)
        return 0.0f;

    switch (s.type)
    {
        case OscType::analog:   return renderAnalog (s);
        case OscType::multiOsc: return renderMulti (s);
        case OscType::fmPair:   return renderFM (s);
        case OscType::noise:    return renderNoise (s);

        case OscType::numTypes:
        default:                return 0.0f;
    }
}

} // namespace vs
