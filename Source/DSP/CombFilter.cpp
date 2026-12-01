#include "DSP/CombFilter.h"

namespace vs
{

void CombFilter::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;

    // The longest delay we need is one period of the lowest comb frequency.
    const int required = (int) std::ceil (sampleRate / 20.0) + 4;
    int size = 1024;
    while (size < required)
        size <<= 1;

    buffer.assign ((size_t) size, 0.0f);
    bufferMask = size - 1;
    writePos = 0;

    reset();
    setParameters (440.0f, 0.0f, 0.0f);
}

void CombFilter::reset() noexcept
{
    std::fill (buffer.begin(), buffer.end(), 0.0f);
    dampState = 0.0f;
    writePos = 0;
}

void CombFilter::setParameters (float frequencyHz, float resonance, float drive) noexcept
{
    const float freq = juce::jlimit (20.0f, 12000.0f, frequencyHz);
    delaySamples = juce::jlimit (2.0f, (float) bufferMask - 2.0f,
                                 (float) (sampleRate / (double) freq));

    feedbackAmount = juce::jlimit (0.0f, 1.0f, resonance) * 0.97f;
    driveGain = 1.0f + drive * 5.0f;
    outputGain = 1.0f / (1.0f + drive * 2.5f);
}

float CombFilter::readInterpolated (float delay) const noexcept
{
    float readPos = (float) writePos - delay;
    while (readPos < 0.0f)
        readPos += (float) (bufferMask + 1);

    const int i0 = (int) readPos & bufferMask;
    const int i1 = (i0 + 1) & bufferMask;
    const float frac = readPos - std::floor (readPos);

    return buffer[(size_t) i0] + frac * (buffer[(size_t) i1] - buffer[(size_t) i0]);
}

float CombFilter::process (float x, bool positivePolarity) noexcept
{
    if (buffer.empty())
        return x;

    const float in = dsp::fastTanh (x * driveGain);
    const float delayed = readInterpolated (delaySamples);

    // One-pole damping keeps long feedback tails from turning into a screech.
    dampState += damping * (delayed - dampState);

    const float fed = positivePolarity ? dampState : -dampState;
    const float out = juce::jlimit (-4.0f, 4.0f, in + fed * feedbackAmount);

    buffer[(size_t) writePos] = out;
    writePos = (writePos + 1) & bufferMask;

    return out * outputGain * 0.7f;
}

} // namespace vs
