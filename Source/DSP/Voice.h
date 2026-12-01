#pragma once

#include "Parameters/ParamIDs.h"
#include "DSP/Oscillator.h"
#include "DSP/FilterSlot.h"
#include "DSP/Envelope.h"
#include "DSP/LFO.h"
#include "DSP/ModMatrix.h"
#include <array>

namespace vs
{

// ---------------------------------------------------------------------------
// Parameter snapshots
//
// The processor reads the APVTS once per block into these plain structs. Voices
// never touch parameters directly, so the audio thread does no atomic loads
// inside its inner loops and the whole engine stays easy to reason about.
// ---------------------------------------------------------------------------

struct OscParamSnapshot
{
    bool    enabled   = false;
    OscType type      = OscType::analog;
    OscWave wave      = OscWave::saw;
    int     octave    = 0;
    int     semi      = 0;
    float   fineCents = 0.0f;
    float   shape     = 0.5f;
    float   modAmount = 0.0f;
    float   sync      = 0.0f;
    float   level     = 0.0f;
    float   pan       = 0.0f;
    bool    keyTrack  = true;
};

struct FilterParamSnapshot
{
    bool       enabled   = false;
    FilterType type      = FilterType::ladderLP24;
    float      cutoffHz  = 1000.0f;
    float      resonance = 0.0f;
    float      drive     = 0.0f;
    float      envAmount = 0.0f;   // -1..1, filter envelope into cutoff
    float      keyTrack  = 0.0f;   // 0..1, note number into cutoff
};

struct GlobalParamSnapshot
{
    float         masterGain    = 0.5f;   // linear
    int           polyphony     = 8;
    GlideMode     glideMode     = GlideMode::off;
    float         glideTimeMs   = 0.0f;
    int           bendRange     = 2;
    float         velSensAmp    = 0.5f;
    FilterRouting routing       = FilterRouting::serial;
    float         filterBalance = 0.5f;
    bool          shaperOn      = false;
    float         shaperDrive   = 0.3f;

    EnvelopeSettings ampEnv, filterEnv, modEnv;
    LfoSettings      lfo1;   // per voice, key syncable
    LfoSettings      lfo2;   // global, owned by the engine

    std::array<OscParamSnapshot, (size_t) kNumOscillators> osc {};
    std::array<FilterParamSnapshot, (size_t) kNumFilters>  filter {};
};

/** Modulation sources that are shared by every voice: the global LFO, MIDI
    controllers and the sequencer lanes. */
struct SharedModValues
{
    float lfo2         = 0.0f;   // -1..1
    float modWheel     = 0.0f;   //  0..1
    float pitchBend    = 0.0f;   // -1..1
    float aftertouch   = 0.0f;   //  0..1
    float expression   = 0.0f;   //  0..1
    float seqCurve     = 0.0f;   // -1..1
    float seqVelocity  = 0.0f;   //  0..1
};

// ---------------------------------------------------------------------------
// Voice
// ---------------------------------------------------------------------------

/** One polyphonic voice: three oscillator slots into two filter slots, with
    its own envelopes and per-voice LFO.

    Audio is rendered per sample; everything derived from modulation is
    refreshed every `kControlBlockSize` samples. The amplitude envelope is the
    exception — it runs per sample, because a stepped amp envelope clicks. */
class Voice
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    /** @param glideFromNote  note number to glide from, or < 0 for no glide */
    void startNote (int midiNote, float velocity, double glideFromNote,
                    std::uint64_t order) noexcept;

    void stopNote() noexcept;

    /** Shortened release, used when this voice has to make room for a new one. */
    void steal() noexcept;

    bool isActive() const noexcept     { return active; }
    bool isReleasing() const noexcept  { return ampEnv.isReleasing(); }
    int  getNote() const noexcept      { return noteNumber; }
    double getCurrentNote() const noexcept { return currentNote; }
    std::uint64_t getOrder() const noexcept { return startOrder; }
    float getLevel() const noexcept    { return ampEnv.current(); }

    void setAftertouch (float value) noexcept { voiceAftertouch = value; }

    /** Adds this voice into the buffer. Caller clears the buffer. */
    void render (const GlobalParamSnapshot& g, const SharedModValues& shared,
                 const ModMatrix& matrix,
                 float* left, float* right, int startSample, int numSamples);

private:
    void updateControlBlock (const GlobalParamSnapshot& g, const SharedModValues& shared,
                             const ModMatrix& matrix) noexcept;

    double sampleRate = 44100.0;
    double blocksPerSecond = 2756.25;

    // --- note state ----------------------------------------------------
    bool   active = false;
    int    noteNumber = 60;
    float  velocity = 0.8f;
    float  velocityGain = 1.0f;
    double currentNote = 60.0;   // follows targetNote through glide
    double targetNote = 60.0;
    float  glideCoeff = 1.0f;
    float  noteRandom = 0.0f;
    float  voiceAftertouch = 0.0f;
    std::uint64_t startOrder = 0;

    // --- dsp -----------------------------------------------------------
    std::array<Oscillator, (size_t) kNumOscillators> oscillators;
    std::array<OscSettings, (size_t) kNumOscillators> oscSettings {};
    std::array<float, (size_t) kNumOscillators> oscGain {};
    std::array<float, (size_t) kNumOscillators> oscPanL {};
    std::array<float, (size_t) kNumOscillators> oscPanR {};

    // [slot][channel] — per-osc panning means the filters have to be stereo
    std::array<std::array<FilterSlot, 2>, (size_t) kNumFilters> filters;

    Envelope ampEnv, filterEnv, modEnv;
    LFO      lfo1;

    dsp::DCBlocker dcL, dcR;

    // --- smoothed per-block targets ------------------------------------
    dsp::OnePole ampGainSmoother;
    dsp::OnePole balanceSmoother;

    float modAmpGain = 1.0f;
    /** LFO 1 rate modulation is a feedback path, so it uses the previous
        block's result rather than creating a circular dependency. */
    float lfo1RateMod = 0.0f;
    float voicePanL = 0.70710678f, voicePanR = 0.70710678f;
    float filterBalance = 0.5f;
    bool  parallelRouting = false;
    bool  shaperActive = false;
    float shaperDriveGain = 1.0f;
    float shaperOutputGain = 1.0f;

    std::uint32_t seedCounter = 1;
};

} // namespace vs
