#pragma once

#include "DSP/DSPUtils.h"
#include <vector>

namespace vs
{

/** Feedback comb filter with a damping pole in the loop.

    The cutoff parameter is read as the comb frequency, so the slot behaves
    like a tuned resonator — plucked strings on a noise burst, metallic combs
    on a saw. Positive and negative feedback give the two classic flavours. */
class CombFilter
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    /** @param frequencyHz  comb fundamental
        @param resonance    0 .. 1, mapped to feedback up to 0.97
        @param drive        0 .. 1 input saturation */
    void setParameters (float frequencyHz, float resonance, float drive) noexcept;

    float process (float x, bool positivePolarity) noexcept;

private:
    float readInterpolated (float delayInSamples) const noexcept;

    double sampleRate = 44100.0;

    std::vector<float> buffer;
    int bufferMask = 0;
    int writePos = 0;

    float delaySamples = 100.0f;
    float feedbackAmount = 0.0f;
    float damping = 0.6f;
    float dampState = 0.0f;
    float driveGain = 1.0f;
    float outputGain = 1.0f;
};

} // namespace vs
