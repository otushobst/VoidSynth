#pragma once

#include "Parameters/ParamIDs.h"
#include "DSP/DSPUtils.h"
#include <array>

namespace vs
{

/** Fully modulated per-oscillator values for one control block.

    The voice builds one of these per oscillator after the mod matrix has run,
    so the oscillator itself never has to know about parameters or modulation. */
struct OscSettings
{
    bool    enabled   = false;
    OscType type      = OscType::analog;
    OscWave wave      = OscWave::saw;
    double  frequency = 440.0;  // Hz, includes every pitch contribution
    float   shape     = 0.5f;   // 0..1  pulse width / detune / ratio / colour
    float   modAmount = 0.0f;   // 0..1  sub level / stack mix / FM index / density
};

/** One oscillator slot. The slot can be any of the OscType flavours and can
    change type between blocks without clicking, because every flavour keeps
    its own state and all of them stay phase-continuous. */
class Oscillator
{
public:
    void prepare (double sampleRate) noexcept;

    /** Resets all phases. `randomise` decorrelates the Multi Osc stack and the
        noise generator, which matters when several voices start together. */
    void reset (bool randomise, std::uint32_t seed = 1) noexcept;

    float process (const OscSettings& s) noexcept;

private:
    float renderAnalog (const OscSettings& s) noexcept;
    float renderMulti  (const OscSettings& s) noexcept;
    float renderFM     (const OscSettings& s) noexcept;
    float renderNoise  (const OscSettings& s) noexcept;

    float renderWave (OscWave wave, double phase, double dt,
                      float pulseWidth, float& triState) noexcept;

    static constexpr int kMultiVoices = 7;

    double sampleRate = 44100.0;
    double invSampleRate = 1.0 / 44100.0;
    float  triLeak = 0.0007f;

    // analog
    double phase = 0.0;
    double subPhase = 0.0;
    float  triState = 0.0f;
    float  subTriState = 0.0f;

    // multi osc
    std::array<double, kMultiVoices> multiPhase {};
    std::array<float,  kMultiVoices> multiTri {};

    // fm pair
    double fmModPhase = 0.0;

    // noise
    dsp::WhiteNoise rng;
    float noiseHoldPhase = 1.0f;
    float noiseHoldValue = 0.0f;
    float pink0 = 0.0f, pink1 = 0.0f, pink2 = 0.0f;
};

} // namespace vs
