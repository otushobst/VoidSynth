#pragma once

#include <juce_core/juce_core.h>
#include <array>

namespace vs
{

// ---------------------------------------------------------------------------
// Fixed engine dimensions. Changing these changes the parameter tree, so bump
// the state version in PluginProcessor if you ever touch them.
// ---------------------------------------------------------------------------
constexpr int kNumOscillators = 3;
constexpr int kNumFilters     = 2;
constexpr int kNumModSlots    = 8;
constexpr int kNumSeqSteps    = 16;
constexpr int kMaxVoices      = 16;

/** Samples between modulation / coefficient updates. Audio itself is rendered
    per sample; everything derived from the mod matrix runs at this rate. */
constexpr int kControlBlockSize = 16;

// ---------------------------------------------------------------------------
// Enumerations. The order of every enum must match the choice list below it,
// because the APVTS stores choice parameters as plain indices.
// ---------------------------------------------------------------------------

enum class OscType
{
    analog = 0,
    multiOsc,
    fmPair,
    noise,
    numTypes
};

enum class OscWave
{
    sine = 0,
    triangle,
    saw,
    square,
    pulse,
    numWaves
};

enum class FilterType
{
    ladderLP24 = 0,
    ladderLP12,
    ladderBP,
    svfLP,
    svfHP,
    svfBP,
    svfNotch,
    combPlus,
    combMinus,
    numTypes
};

enum class FilterRouting
{
    serial = 0,
    parallel,
    numRoutings
};

enum class LfoWave
{
    sine = 0,
    triangle,
    sawUp,
    sawDown,
    square,
    randomStep,
    randomSmooth,
    numWaves
};

enum class SeqMode
{
    off = 0,
    run,        // runs free / with the host transport
    keyTrigger, // restarts and transposes when a key is pressed
    step,       // advances one step per incoming note-on
    numModes
};

enum class SeqDirection
{
    forward = 0,
    reverse,
    pendulum,
    random,
    numDirections
};

enum class GlideMode
{
    off = 0,
    legato,
    always,
    numModes
};

enum class ModSource
{
    none = 0,
    lfo1,
    lfo2,
    modEnv,
    filterEnv,
    ampEnv,
    velocity,
    keyTrack,
    modWheel,
    pitchBend,
    aftertouch,
    expression,
    seqCurve,
    seqVelocity,
    noteRandom,
    constant,
    numSources
};

enum class ModDest
{
    none = 0,
    osc1Pitch,
    osc2Pitch,
    osc3Pitch,
    allOscPitch,
    osc1Shape,
    osc2Shape,
    osc3Shape,
    osc1Mod,
    osc2Mod,
    osc3Mod,
    osc1Level,
    osc2Level,
    osc3Level,
    filter1Cutoff,
    filter1Res,
    filter1Drive,
    filter2Cutoff,
    filter2Res,
    filter2Drive,
    filterBalance,
    ampLevel,
    pan,
    lfo1Rate,
    lfo2Rate,
    // Appended rather than inserted: a choice parameter stores its index, so
    // reordering this enum would silently rewrite every saved patch.
    osc1Sync,
    osc2Sync,
    osc3Sync,
    numDests
};

// ---------------------------------------------------------------------------
// Choice lists
// ---------------------------------------------------------------------------
namespace choices
{
    inline juce::StringArray oscType()   { return { "Analog", "Multi Osc", "FM Pair", "Noise" }; }
    inline juce::StringArray oscWave()   { return { "Sine", "Triangle", "Saw", "Square", "Pulse" }; }

    inline juce::StringArray filterType()
    {
        return { "Ladder LP 24", "Ladder LP 12", "Ladder BP",
                 "SVF LP", "SVF HP", "SVF BP", "SVF Notch",
                 "Comb +", "Comb -" };
    }

    inline juce::StringArray filterRouting() { return { "Serial", "Parallel" }; }

    inline juce::StringArray lfoWave()
    {
        return { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "Smooth Rnd" };
    }

    inline juce::StringArray seqMode()      { return { "Off", "Run", "Key Trigger", "Step" }; }
    inline juce::StringArray seqDirection() { return { "Forward", "Reverse", "Pendulum", "Random" }; }
    inline juce::StringArray glideMode()    { return { "Off", "Legato", "Always" }; }

    /** Tempo-synced note divisions, shared by the LFOs and the sequencer. */
    inline juce::StringArray syncDivision()
    {
        return { "8/1", "4/1", "2/1", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32",
                 "1/2T", "1/4T", "1/8T", "1/16T", "1/4D", "1/8D", "1/16D" };
    }

    /** Length of one cycle of the division above, in beats (quarter notes). */
    inline std::array<double, 16> syncDivisionBeats()
    {
        return { 32.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125,
                 4.0 / 3.0, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0,
                 1.5, 0.75, 0.375 };
    }

    inline juce::StringArray modSource()
    {
        return { "None", "LFO 1", "LFO 2", "Mod Env", "Filter Env", "Amp Env",
                 "Velocity", "Key Track", "Mod Wheel", "Pitch Bend", "Aftertouch",
                 "Expression", "Seq Curve", "Seq Velocity", "Note Random", "Constant" };
    }

    inline juce::StringArray modDest()
    {
        return { "None",
                 "Osc 1 Pitch", "Osc 2 Pitch", "Osc 3 Pitch", "All Osc Pitch",
                 "Osc 1 Shape", "Osc 2 Shape", "Osc 3 Shape",
                 "Osc 1 Mod", "Osc 2 Mod", "Osc 3 Mod",
                 "Osc 1 Level", "Osc 2 Level", "Osc 3 Level",
                 "Filter 1 Cutoff", "Filter 1 Reso", "Filter 1 Drive",
                 "Filter 2 Cutoff", "Filter 2 Reso", "Filter 2 Drive",
                 "Filter Balance", "Amp Level", "Pan",
                 "LFO 1 Rate", "LFO 2 Rate",
                 "Osc 1 Sync", "Osc 2 Sync", "Osc 3 Sync" };
    }
}

// ---------------------------------------------------------------------------
// Parameter IDs
//
// Flat (global) IDs are compile-time constants; everything that exists once
// per slot is built by the helpers so the DSP and the GUI cannot disagree.
// ---------------------------------------------------------------------------
namespace pid
{
    // --- global --------------------------------------------------------
    inline constexpr const char* masterVolume = "master_volume";
    inline constexpr const char* polyphony    = "polyphony";
    inline constexpr const char* glideMode    = "glide_mode";
    inline constexpr const char* glideTime    = "glide_time";
    inline constexpr const char* bendRange    = "bend_range";
    inline constexpr const char* velSensAmp   = "vel_sens_amp";
    inline constexpr const char* filterRouting = "filter_routing";
    inline constexpr const char* filterBalance = "filter_balance";
    inline constexpr const char* shaperOn     = "shaper_on";
    inline constexpr const char* shaperDrive  = "shaper_drive";

    // --- envelopes -----------------------------------------------------
    inline constexpr const char* ampAttack  = "amp_attack";
    inline constexpr const char* ampDecay   = "amp_decay";
    inline constexpr const char* ampSustain = "amp_sustain";
    inline constexpr const char* ampRelease = "amp_release";

    inline constexpr const char* modAttack  = "mod_attack";
    inline constexpr const char* modDecay   = "mod_decay";
    inline constexpr const char* modSustain = "mod_sustain";
    inline constexpr const char* modRelease = "mod_release";

    inline constexpr const char* fltAttack  = "flt_attack";
    inline constexpr const char* fltDecay   = "flt_decay";
    inline constexpr const char* fltSustain = "flt_sustain";
    inline constexpr const char* fltRelease = "flt_release";

    // --- LFOs ----------------------------------------------------------
    inline constexpr const char* lfo1Wave    = "lfo1_wave";
    inline constexpr const char* lfo1Rate    = "lfo1_rate";
    inline constexpr const char* lfo1Sync    = "lfo1_sync";
    inline constexpr const char* lfo1Div     = "lfo1_div";
    inline constexpr const char* lfo1Delay   = "lfo1_delay";
    inline constexpr const char* lfo1KeySync = "lfo1_keysync";

    inline constexpr const char* lfo2Wave    = "lfo2_wave";
    inline constexpr const char* lfo2Rate    = "lfo2_rate";
    inline constexpr const char* lfo2Sync    = "lfo2_sync";
    inline constexpr const char* lfo2Div     = "lfo2_div";

    // --- sequencer -----------------------------------------------------
    inline constexpr const char* seqMode      = "seq_mode";
    inline constexpr const char* seqDirection = "seq_direction";
    inline constexpr const char* seqLength    = "seq_length";
    inline constexpr const char* seqDiv       = "seq_div";
    inline constexpr const char* seqOctave    = "seq_octave";
    inline constexpr const char* seqGateScale = "seq_gate_scale";
    inline constexpr const char* seqRootNote  = "seq_root_note";

    // --- per-slot helpers ----------------------------------------------
    inline juce::String osc (int slot, const char* name)
    {
        return "osc" + juce::String (slot + 1) + "_" + name;
    }

    inline juce::String filter (int slot, const char* name)
    {
        return "flt" + juce::String (slot + 1) + "_" + name;
    }

    inline juce::String mod (int slot, const char* name)
    {
        return "mod" + juce::String (slot + 1) + "_" + name;
    }

    inline juce::String step (int index, const char* name)
    {
        return "step" + juce::String (index + 1) + "_" + name;
    }

    // Suffixes used with the helpers above.
    namespace oscParam
    {
        inline constexpr const char* on    = "on";
        inline constexpr const char* type  = "type";
        inline constexpr const char* wave  = "wave";
        inline constexpr const char* octave = "octave";
        inline constexpr const char* semi  = "semi";
        inline constexpr const char* fine  = "fine";
        inline constexpr const char* shape = "shape";
        inline constexpr const char* modAmt = "mod";
        // Not called `sync`: these names get pulled in with a using-directive,
        // and POSIX already has a global ::sync().
        inline constexpr const char* syncAmount = "sync";
        inline constexpr const char* level = "level";
        inline constexpr const char* pan   = "pan";
        inline constexpr const char* keyTrack = "keytrack";
    }

    namespace filterParam
    {
        inline constexpr const char* on      = "on";
        inline constexpr const char* type    = "type";
        inline constexpr const char* cutoff  = "cutoff";
        inline constexpr const char* reso    = "reso";
        inline constexpr const char* drive   = "drive";
        inline constexpr const char* envAmt  = "env";
        inline constexpr const char* keyTrack = "keytrack";
    }

    namespace modParam
    {
        inline constexpr const char* source = "src";
        inline constexpr const char* dest   = "dst";
        inline constexpr const char* amount = "amt";
        inline constexpr const char* scale  = "scale";
    }

    namespace stepParam
    {
        inline constexpr const char* on    = "on";
        inline constexpr const char* note  = "note";
        inline constexpr const char* vel   = "vel";
        inline constexpr const char* gate  = "gate";
        inline constexpr const char* curve = "curve";
    }
}

} // namespace vs
