#include "DSP/StateVariableFilter.h"

namespace vs
{

void StateVariableFilter::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    reset();
    setParameters (1000.0f, 0.0f, 0.0f);
}

void StateVariableFilter::reset() noexcept
{
    ic1 = ic2 = 0.0f;
}

void StateVariableFilter::setParameters (float cutoffHz, float resonance, float drive) noexcept
{
    const double fc = juce::jlimit (10.0, sampleRate * 0.49, (double) cutoffHz);
    const double g = std::tan (dsp::kPi * fc / sampleRate);

    const float q = 0.5f + juce::jlimit (0.0f, 0.995f, resonance) * 19.5f;
    k = 1.0f / q;

    const double denom = 1.0 / (1.0 + g * (g + (double) k));
    a1 = (float) denom;
    a2 = (float) (g * denom);
    a3 = (float) (g * g * denom);

    driveGain = 1.0f + drive * 7.0f;
    outputGain = 1.0f / (1.0f + drive * 3.0f);
}

float StateVariableFilter::process (float x, Mode mode) noexcept
{
    const float v0 = dsp::fastTanh (x * driveGain);

    const float v3 = v0 - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;

    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;

    float out = 0.0f;
    switch (mode)
    {
        case Mode::lowpass:  out = v2; break;
        case Mode::bandpass: out = v1 * k; break;            // unity gain at fc
        case Mode::highpass: out = v0 - k * v1 - v2; break;
        case Mode::notch:    out = v0 - k * v1; break;
    }

    return out * outputGain;
}

} // namespace vs
