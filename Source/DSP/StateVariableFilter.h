#pragma once

#include "DSP/DSPUtils.h"

namespace vs
{

/** 12 dB/oct topology-preserving state variable filter (Simper).

    One run produces lowpass, bandpass, highpass and notch simultaneously, it
    stays stable under fast cutoff modulation, and it costs a handful of
    multiplies — which is what makes it the right partner to the ladder. */
class StateVariableFilter
{
public:
    enum class Mode { lowpass, highpass, bandpass, notch };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** @param cutoffHz   20 Hz .. just below Nyquist
        @param resonance  0 .. 1, mapped to Q between 0.5 and ~20
        @param drive      0 .. 1 input saturation */
    void setParameters (float cutoffHz, float resonance, float drive) noexcept;

    float process (float x, Mode mode) noexcept;

private:
    double sampleRate = 44100.0;

    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float k = 1.0f;                 // 1/Q
    float driveGain = 1.0f;
    float outputGain = 1.0f;

    float ic1 = 0.0f, ic2 = 0.0f;   // integrator state
};

} // namespace vs
