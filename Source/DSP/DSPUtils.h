#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <cstdint>

namespace vs::dsp
{

constexpr double kPi     = 3.14159265358979323846;
constexpr double kTwoPi  = 6.28318530717958647692;

// ---------------------------------------------------------------------------
// Pitch
// ---------------------------------------------------------------------------

/** MIDI note (fractional allowed) to Hz, A4 = 440 Hz. */
inline double noteToHz (double midiNote) noexcept
{
    return 440.0 * std::exp2 ((midiNote - 69.0) / 12.0);
}

/** Multiplier for a pitch offset in semitones. */
inline double semitonesToRatio (double semis) noexcept
{
    return std::exp2 (semis / 12.0);
}

// ---------------------------------------------------------------------------
// Fast sine
//
// Parabolic approximation with one correction term: < 0.1 % error, which sits
// far below the noise floor of anything else in the signal path and costs a
// fraction of std::sin. Used wherever a sine runs at audio rate.
// ---------------------------------------------------------------------------
inline float fastSin (float x) noexcept   // x in [-pi, pi]
{
    constexpr float b = 4.0f / (float) kPi;
    constexpr float c = -4.0f / (float) (kPi * kPi);
    constexpr float p = 0.225f;

    const float y = b * x + c * x * std::abs (x);
    return p * (y * std::abs (y) - y) + y;
}

/** sin(2*pi*phase) for a normalised phase. Phase need not be wrapped. */
inline float sineFromPhase (double phase) noexcept
{
    const double wrapped = phase - std::floor (phase);
    const float  x = (float) (wrapped * kTwoPi - kPi);
    return -fastSin (x);   // sin(x + pi) == -sin(x)
}

// ---------------------------------------------------------------------------
// Band-limited step / ramp corrections
//
// polyBlep removes the aliasing from a value discontinuity (saw, square);
// polyBlamp does the same for a slope discontinuity (triangle).
// `t` is the phase at the sample, `dt` the phase increment per sample.
// ---------------------------------------------------------------------------
inline float polyBlep (double t, double dt) noexcept
{
    if (dt <= 0.0)
        return 0.0f;

    if (t < dt)
    {
        t /= dt;
        return (float) (t + t - t * t - 1.0);
    }

    if (t > 1.0 - dt)
    {
        t = (t - 1.0) / dt;
        return (float) (t * t + t + t + 1.0);
    }

    return 0.0f;
}

/** polyBlep with the post-discontinuity branch suppressed.

    Used on the sample right after a hard-sync reset: the phase there looks as
    though the oscillator had just wrapped, so the ordinary correction would
    fire for a step that never happened. The sync step is corrected separately,
    with its own measured amplitude. */
inline float polyBlepWithoutLeadingStep (double t, double dt) noexcept
{
    if (dt <= 0.0 || t < dt)
        return 0.0f;

    return polyBlep (t, dt);
}

inline float polyBlamp (double t, double dt) noexcept
{
    if (dt <= 0.0)
        return 0.0f;

    if (t < dt)
    {
        t = t / dt - 1.0;
        return (float) (-1.0 / 3.0 * t * t * t);
    }

    if (t > 1.0 - dt)
    {
        t = (t - 1.0) / dt + 1.0;
        return (float) (1.0 / 3.0 * t * t * t);
    }

    return 0.0f;
}

inline double wrapPhase (double p) noexcept
{
    return p - std::floor (p);
}

// ---------------------------------------------------------------------------
// Saturation
// ---------------------------------------------------------------------------

/** Cheap tanh stand-in, monotonic and bounded on [-1, 1]. */
inline float softClip (float x) noexcept
{
    const float ax = std::abs (x);
    if (ax < 1.0f)
        return x * (1.5f - 0.5f * x * x);
    return x > 0.0f ? 1.0f : -1.0f;
}

/** Rational tanh approximation; closer to the real curve than softClip. */
inline float fastTanh (float x) noexcept
{
    x = juce::jlimit (-4.97f, 4.97f, x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// ---------------------------------------------------------------------------
// Noise
// ---------------------------------------------------------------------------
class WhiteNoise
{
public:
    explicit WhiteNoise (std::uint32_t seed = 0x9E3779B9u) : state (seed | 1u) {}

    void setSeed (std::uint32_t seed) noexcept { state = seed | 1u; }

    /** Uniform white noise in [-1, 1]. */
    float next() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (float) (std::int32_t) state * 4.656613e-10f;
    }

    /** Uniform value in [0, 1]. */
    float nextUnipolar() noexcept
    {
        return next() * 0.5f + 0.5f;
    }

private:
    std::uint32_t state;
};

// ---------------------------------------------------------------------------
// Smoothing
// ---------------------------------------------------------------------------

/** One-pole smoother for control signals. */
class OnePole
{
public:
    void prepare (double sampleRate, float timeMs) noexcept
    {
        setTime (sampleRate, timeMs);
        y = 0.0f;
    }

    void setTime (double sampleRate, float timeMs) noexcept
    {
        if (timeMs <= 0.0f || sampleRate <= 0.0)
            coeff = 1.0f;
        else
            coeff = 1.0f - std::exp (float (-1.0 / (0.001 * timeMs * sampleRate)));
    }

    void snapTo (float value) noexcept { y = value; }

    float process (float target) noexcept
    {
        y += coeff * (target - y);
        return y;
    }

    float current() const noexcept { return y; }

private:
    float coeff = 1.0f;
    float y = 0.0f;
};

/** Removes DC from a signal; used after the shaper and the triangle integrator. */
class DCBlocker
{
public:
    void prepare (double sampleRate) noexcept
    {
        // ~10 Hz corner
        coeff = (float) std::exp (-kTwoPi * 10.0 / sampleRate);
        x1 = y1 = 0.0f;
    }

    float process (float x) noexcept
    {
        const float y = x - x1 + coeff * y1;
        x1 = x;
        y1 = y;
        return y;
    }

private:
    float coeff = 0.999f, x1 = 0.0f, y1 = 0.0f;
};

} // namespace vs::dsp
