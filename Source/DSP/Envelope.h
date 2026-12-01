#pragma once

#include "DSP/DSPUtils.h"

namespace vs
{

struct EnvelopeSettings
{
    float attackMs  = 5.0f;
    float decayMs   = 300.0f;
    float sustain   = 0.8f;   // 0..1
    float releaseMs = 200.0f;
};

/** Analogue-style ADSR built from exponential segments.

    Each stage approaches a target slightly beyond its end point, which is what
    gives an analogue envelope its characteristic curve — a linear ramp reads as
    synthetic, and a pure exponential never arrives. */
class Envelope
{
public:
    enum class Stage { idle, attack, decay, sustain, release };

    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Safe to call every control block; recalculates only on change. */
    void setSettings (const EnvelopeSettings& newSettings) noexcept;

    void noteOn() noexcept;
    void noteOff() noexcept;

    /** Forces a short release, used when a voice has to be stolen. */
    void fastRelease (float milliseconds = 4.0f) noexcept;

    float process() noexcept;

    float  current() const noexcept { return output; }
    Stage  stage()   const noexcept { return currentStage; }
    bool   isActive() const noexcept { return currentStage != Stage::idle; }
    bool   isReleasing() const noexcept { return currentStage == Stage::release; }

private:
    void recalculate() noexcept;

    /** Coefficient for an exponential segment that covers its span in
        `rateInSamples`, aiming `targetRatio` past the destination. */
    static float coefficientFor (float rateInSamples, float targetRatio) noexcept;

    static constexpr float kAttackRatio = 0.3f;     // gentle knee at the top
    static constexpr float kDecayRatio  = 0.0002f;  // near-exponential fall

    double sampleRate = 44100.0;
    EnvelopeSettings settings;
    bool needsRecalc = true;

    Stage currentStage = Stage::idle;
    float output = 0.0f;
    bool  fastReleaseActive = false;

    float attackCoef = 0.0f,  attackBase = 1.0f;
    float decayCoef = 0.0f,   decayBase = 0.0f;
    float releaseCoef = 0.0f, releaseBase = 0.0f;
    float sustainLevel = 0.8f;
};

} // namespace vs
