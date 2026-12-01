#pragma once

#include "DSP/DSPUtils.h"
#include <array>

namespace vs
{

/** Transistor-ladder lowpass: four TPT one-poles inside a saturating feedback
    loop, run at 2x so the nonlinearity does not fold back into the audio band.

    Mode mixing follows the usual ladder taps, so one filter covers 24 dB and
    12 dB lowpass plus a bandpass. */
class LadderFilter
{
public:
    enum class Mode { lp24, lp12, bp };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Call once per control block.
        @param cutoffHz   20 Hz .. just below Nyquist
        @param resonance  0 .. 1, where 1 is on the edge of self-oscillation
        @param drive      0 .. 1 input saturation */
    void setParameters (float cutoffHz, float resonance, float drive) noexcept;

    float process (float x, Mode mode) noexcept;

private:
    double sampleRate = 44100.0;
    double oversampledRate = 88200.0;

    float g = 0.5f;          // TPT one-pole coefficient
    float k = 0.0f;          // feedback amount, 0 .. ~3.95
    float driveGain = 1.0f;
    float inputGain = 1.0f;  // resonance loss compensation
    float outputGain = 1.0f; // undoes the drive boost

    std::array<float, 4> state {};
    float feedback = 0.0f;
};

} // namespace vs
