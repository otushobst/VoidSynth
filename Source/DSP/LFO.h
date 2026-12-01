#pragma once

#include "Parameters/ParamIDs.h"
#include "DSP/DSPUtils.h"

namespace vs
{

struct LfoSettings
{
    LfoWave wave        = LfoWave::sine;
    double  frequencyHz = 1.0;   // caller resolves tempo sync into Hz
    float   delayMs     = 0.0f;  // onset delay before the LFO fades in
    bool    keySync     = true;  // restart phase on note-on
};

/** Low frequency oscillator, stepped once per control block.

    Running at control rate rather than audio rate is deliberate: at the
    default 16-sample block that is still a ~3 kHz update rate, far above
    anything an LFO needs, and it keeps 16 voices worth of modulation cheap. */
class LFO
{
public:
    void prepare (double sampleRate, int updateIntervalSamples) noexcept;
    void reset (bool randomisePhase = false, std::uint32_t seed = 1) noexcept;

    void setSettings (const LfoSettings& newSettings) noexcept;

    /** Restarts phase and the onset delay if key sync is on. */
    void noteOn() noexcept;

    /** Advances one control block and returns a bipolar value in [-1, 1]. */
    float process() noexcept;

    float current() const noexcept { return value; }

private:
    float waveValue (double ph) noexcept;

    double sampleRate = 44100.0;
    int    updateInterval = 16;
    double blocksPerSecond = 2756.25;

    LfoSettings settings;

    double phase = 0.0;
    double increment = 0.0;
    float  value = 0.0f;

    // onset delay, counted in control blocks
    int delayBlocks = 0;
    int delayCounter = 0;
    float fadeGain = 1.0f;

    // random waveforms
    dsp::WhiteNoise rng;
    float randomCurrent = 0.0f;
    float randomNext = 0.0f;
};

} // namespace vs
