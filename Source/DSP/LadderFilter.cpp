#include "DSP/LadderFilter.h"

namespace vs
{

void LadderFilter::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    oversampledRate = sampleRate * 2.0;
    reset();
    setParameters (1000.0f, 0.0f, 0.0f);
}

void LadderFilter::reset() noexcept
{
    state.fill (0.0f);
    feedback = 0.0f;
}

void LadderFilter::setParameters (float cutoffHz, float resonance, float drive) noexcept
{
    const double fc = juce::jlimit (10.0, oversampledRate * 0.45, (double) cutoffHz);
    const double t = std::tan (dsp::kPi * fc / oversampledRate);
    g = (float) (t / (1.0 + t));

    // 4.0 is exact self-oscillation; stopping just short keeps it musical.
    k = juce::jlimit (0.0f, 1.0f, resonance) * 3.95f;

    driveGain = 1.0f + drive * 7.0f;
    inputGain = 1.0f + 0.5f * k;          // the loop costs passband gain
    outputGain = 1.0f / (1.0f + drive * 3.0f);
}

float LadderFilter::process (float x, Mode mode) noexcept
{
    float out = 0.0f;

    // Zero-order-hold 2x oversampling. The lowpass itself is the decimator,
    // which is adequate here because the stopband is already 24 dB/oct.
    for (int pass = 0; pass < 2; ++pass)
    {
        float u = x * driveGain * inputGain - k * feedback;
        u = dsp::fastTanh (u);

        float v = (u - state[0]) * g;
        const float y1 = v + state[0];
        state[0] = y1 + v;

        v = (y1 - state[1]) * g;
        const float y2 = v + state[1];
        state[1] = y2 + v;

        v = (y2 - state[2]) * g;
        const float y3 = v + state[2];
        state[2] = y3 + v;

        v = (y3 - state[3]) * g;
        const float y4 = v + state[3];
        state[3] = y4 + v;

        feedback = y4;

        switch (mode)
        {
            case Mode::lp24: out = y4; break;
            case Mode::lp12: out = y2; break;
            case Mode::bp:   out = 4.0f * (y2 - y4); break;
        }
    }

    return out * outputGain;
}

} // namespace vs
