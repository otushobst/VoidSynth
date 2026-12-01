#include "Parameters/ParameterLayout.h"
#include "Parameters/ParamIDs.h"

namespace vs
{

namespace
{
    constexpr int kVersionHint = 1;

    using FloatParam  = juce::AudioParameterFloat;
    using ChoiceParam = juce::AudioParameterChoice;
    using BoolParam   = juce::AudioParameterBool;
    using IntParam    = juce::AudioParameterInt;

    juce::ParameterID makeID (const juce::String& id)
    {
        return { id, kVersionHint };
    }

    // --- text formatters ----------------------------------------------------

    juce::String hzToText (float v, int)
    {
        if (v >= 1000.0f)
            return juce::String (v / 1000.0f, 2) + " kHz";
        return juce::String (v, v < 100.0f ? 1 : 0) + " Hz";
    }

    juce::String msToText (float v, int)
    {
        if (v >= 1000.0f)
            return juce::String (v / 1000.0f, 2) + " s";
        return juce::String (v, v < 10.0f ? 2 : 1) + " ms";
    }

    juce::String percentToText (float v, int)
    {
        return juce::String (juce::roundToInt (v * 100.0f)) + " %";
    }

    juce::String bipolarPercentToText (float v, int)
    {
        const auto pct = juce::roundToInt (v * 100.0f);
        return (pct > 0 ? "+" : "") + juce::String (pct) + " %";
    }

    juce::String dbToText (float v, int)
    {
        if (v <= -59.9f)
            return "-inf";
        return juce::String (v, 1) + " dB";
    }

    juce::String centsToText (float v, int)
    {
        const auto c = juce::roundToInt (v);
        return (c > 0 ? "+" : "") + juce::String (c) + " ct";
    }

    /** Sync reads as a ratio, because that is what the ear hears. */
    juce::String syncRatioToText (float v, int)
    {
        if (v < 0.005f)
            return "off";
        return juce::String (1.0f + v * 7.0f, 2) + "x";
    }

    juce::String panToText (float v, int)
    {
        if (std::abs (v) < 0.005f)
            return "C";
        const auto amount = juce::roundToInt (std::abs (v) * 100.0f);
        return (v < 0.0f ? "L" : "R") + juce::String (" ") + juce::String (amount);
    }

    juce::String signedIntToText (int v, int)
    {
        return (v > 0 ? "+" : "") + juce::String (v);
    }

    juce::String noteNumberToText (int v, int)
    {
        return juce::MidiMessage::getMidiNoteName (v, true, true, 3);
    }

    // --- range helpers ------------------------------------------------------

    /** Range whose centre sits at `centre`, which is how musical controls
        (cutoff, times, rates) should feel under the mouse. */
    juce::NormalisableRange<float> skewedRange (float min, float max, float centre)
    {
        juce::NormalisableRange<float> range { min, max };
        range.setSkewForCentre (centre);
        return range;
    }

    juce::NormalisableRange<float> linearRange (float min, float max, float step = 0.0f)
    {
        return { min, max, step };
    }

    // Time ranges shared by all three envelopes.
    juce::NormalisableRange<float> attackRange()  { return skewedRange (0.1f, 10000.0f, 50.0f); }
    juce::NormalisableRange<float> decayRange()   { return skewedRange (1.0f, 20000.0f, 300.0f); }
    juce::NormalisableRange<float> releaseRange() { return skewedRange (1.0f, 20000.0f, 300.0f); }

    void addOscillator (juce::AudioProcessorParameterGroup& parent, int slot)
    {
        const auto n = juce::String (slot + 1);
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            "osc" + n, "Oscillator " + n, "|");

        using namespace pid::oscParam;

        group->addChild (std::make_unique<BoolParam> (
            makeID (pid::osc (slot, on)), "Osc " + n + " On", slot == 0));

        group->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::osc (slot, type)), "Osc " + n + " Type",
            choices::oscType(), 0));

        group->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::osc (slot, wave)), "Osc " + n + " Wave",
            choices::oscWave(), static_cast<int> (OscWave::saw)));

        group->addChild (std::make_unique<IntParam> (
            makeID (pid::osc (slot, octave)), "Osc " + n + " Octave",
            -4, 4, 0, juce::AudioParameterIntAttributes().withStringFromValueFunction (signedIntToText)));

        group->addChild (std::make_unique<IntParam> (
            makeID (pid::osc (slot, semi)), "Osc " + n + " Semi",
            -12, 12, 0, juce::AudioParameterIntAttributes().withStringFromValueFunction (signedIntToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::osc (slot, fine)), "Osc " + n + " Fine",
            linearRange (-100.0f, 100.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (centsToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::osc (slot, shape)), "Osc " + n + " Shape",
            linearRange (0.0f, 1.0f), 0.5f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::osc (slot, modAmt)), "Osc " + n + " Mod",
            linearRange (0.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        // Hard sync ratio, 1x at zero up to 8x. Analog slots only.
        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::osc (slot, syncAmount)), "Osc " + n + " Sync",
            linearRange (0.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (syncRatioToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::osc (slot, level)), "Osc " + n + " Level",
            linearRange (0.0f, 1.0f), slot == 0 ? 0.8f : 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::osc (slot, pan)), "Osc " + n + " Pan",
            linearRange (-1.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (panToText)));

        group->addChild (std::make_unique<BoolParam> (
            makeID (pid::osc (slot, keyTrack)), "Osc " + n + " Key Track", true));

        parent.addChild (std::move (group));
    }

    void addFilter (juce::AudioProcessorParameterGroup& parent, int slot)
    {
        const auto n = juce::String (slot + 1);
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            "flt" + n, "Filter " + n, "|");

        using namespace pid::filterParam;

        group->addChild (std::make_unique<BoolParam> (
            makeID (pid::filter (slot, on)), "Filter " + n + " On", slot == 0));

        group->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::filter (slot, type)), "Filter " + n + " Type",
            choices::filterType(), 0));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::filter (slot, cutoff)), "Filter " + n + " Cutoff",
            skewedRange (20.0f, 20000.0f, 1000.0f), slot == 0 ? 2000.0f : 8000.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (hzToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::filter (slot, reso)), "Filter " + n + " Reso",
            linearRange (0.0f, 1.0f), 0.2f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::filter (slot, drive)), "Filter " + n + " Drive",
            linearRange (0.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::filter (slot, envAmt)), "Filter " + n + " Env",
            linearRange (-1.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (bipolarPercentToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::filter (slot, keyTrack)), "Filter " + n + " Key Track",
            linearRange (0.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        parent.addChild (std::move (group));
    }

    std::unique_ptr<juce::AudioProcessorParameterGroup> makeEnvelopeGroup (
        const juce::String& groupID, const juce::String& displayName,
        const char* aID, const char* dID, const char* sID, const char* rID,
        float defA, float defD, float defS, float defR)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (groupID, displayName, "|");

        group->addChild (std::make_unique<FloatParam> (
            makeID (aID), displayName + " Attack", attackRange(), defA,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (msToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (dID), displayName + " Decay", decayRange(), defD,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (msToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (sID), displayName + " Sustain", linearRange (0.0f, 1.0f), defS,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (rID), displayName + " Release", releaseRange(), defR,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (msToText)));

        return group;
    }

    void addModSlot (juce::AudioProcessorParameterGroup& parent, int slot)
    {
        const auto n = juce::String (slot + 1);
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            "mod" + n, "Mod Bus " + n, "|");

        using namespace pid::modParam;

        group->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::mod (slot, source)), "Mod " + n + " Source",
            choices::modSource(), 0));

        group->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::mod (slot, dest)), "Mod " + n + " Dest",
            choices::modDest(), 0));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::mod (slot, amount)), "Mod " + n + " Amount",
            linearRange (-1.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (bipolarPercentToText)));

        group->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::mod (slot, scale)), "Mod " + n + " Scale",
            choices::modSource(), 0));

        parent.addChild (std::move (group));
    }

    void addStep (juce::AudioProcessorParameterGroup& parent, int index)
    {
        const auto n = juce::String (index + 1);
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            "step" + n, "Step " + n, "|");

        using namespace pid::stepParam;

        group->addChild (std::make_unique<BoolParam> (
            makeID (pid::step (index, on)), "Step " + n + " On", true));

        group->addChild (std::make_unique<IntParam> (
            makeID (pid::step (index, note)), "Step " + n + " Note",
            -24, 24, 0, juce::AudioParameterIntAttributes().withStringFromValueFunction (signedIntToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::step (index, vel)), "Step " + n + " Velocity",
            linearRange (0.0f, 1.0f), 0.8f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::step (index, gate)), "Step " + n + " Gate",
            linearRange (0.05f, 1.5f), 0.5f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        group->addChild (std::make_unique<FloatParam> (
            makeID (pid::step (index, curve)), "Step " + n + " Curve",
            linearRange (-1.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (bipolarPercentToText)));

        parent.addChild (std::move (group));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // ---------------------------------------------------------------- global
    {
        auto global = std::make_unique<juce::AudioProcessorParameterGroup> ("global", "Global", "|");

        global->addChild (std::make_unique<FloatParam> (
            makeID (pid::masterVolume), "Master Volume",
            skewedRange (-60.0f, 6.0f, -12.0f), -6.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (dbToText)));

        global->addChild (std::make_unique<IntParam> (
            makeID (pid::polyphony), "Polyphony", 1, kMaxVoices, 8));

        global->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::glideMode), "Glide Mode", choices::glideMode(), 0));

        global->addChild (std::make_unique<FloatParam> (
            makeID (pid::glideTime), "Glide Time",
            skewedRange (0.0f, 2000.0f, 150.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (msToText)));

        global->addChild (std::make_unique<IntParam> (
            makeID (pid::bendRange), "Bend Range", 0, 24, 2));

        global->addChild (std::make_unique<FloatParam> (
            makeID (pid::velSensAmp), "Velocity > Amp",
            linearRange (0.0f, 1.0f), 0.5f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        global->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::filterRouting), "Filter Routing", choices::filterRouting(), 0));

        global->addChild (std::make_unique<FloatParam> (
            makeID (pid::filterBalance), "Filter Balance",
            linearRange (0.0f, 1.0f), 0.5f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        global->addChild (std::make_unique<BoolParam> (
            makeID (pid::shaperOn), "Shaper On", false));

        global->addChild (std::make_unique<FloatParam> (
            makeID (pid::shaperDrive), "Shaper Drive",
            linearRange (0.0f, 1.0f), 0.3f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));

        layout.add (std::move (global));
    }

    // ----------------------------------------------------------- oscillators
    {
        auto oscs = std::make_unique<juce::AudioProcessorParameterGroup> ("oscillators", "Oscillators", "|");
        for (int i = 0; i < kNumOscillators; ++i)
            addOscillator (*oscs, i);
        layout.add (std::move (oscs));
    }

    // --------------------------------------------------------------- filters
    {
        auto filters = std::make_unique<juce::AudioProcessorParameterGroup> ("filters", "Filters", "|");
        for (int i = 0; i < kNumFilters; ++i)
            addFilter (*filters, i);
        layout.add (std::move (filters));
    }

    // ------------------------------------------------------------- envelopes
    {
        auto envs = std::make_unique<juce::AudioProcessorParameterGroup> ("envelopes", "Envelopes", "|");

        envs->addChild (makeEnvelopeGroup ("ampEnv", "Amp Env",
            pid::ampAttack, pid::ampDecay, pid::ampSustain, pid::ampRelease,
            5.0f, 400.0f, 0.8f, 200.0f));

        envs->addChild (makeEnvelopeGroup ("fltEnv", "Filter Env",
            pid::fltAttack, pid::fltDecay, pid::fltSustain, pid::fltRelease,
            5.0f, 300.0f, 0.3f, 200.0f));

        envs->addChild (makeEnvelopeGroup ("modEnv", "Mod Env",
            pid::modAttack, pid::modDecay, pid::modSustain, pid::modRelease,
            5.0f, 300.0f, 0.0f, 200.0f));

        layout.add (std::move (envs));
    }

    // ------------------------------------------------------------------ LFOs
    {
        auto lfos = std::make_unique<juce::AudioProcessorParameterGroup> ("lfos", "LFOs", "|");

        auto lfo1 = std::make_unique<juce::AudioProcessorParameterGroup> ("lfo1", "LFO 1", "|");
        lfo1->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::lfo1Wave), "LFO 1 Wave", choices::lfoWave(), static_cast<int> (LfoWave::triangle)));
        lfo1->addChild (std::make_unique<FloatParam> (
            makeID (pid::lfo1Rate), "LFO 1 Rate", skewedRange (0.01f, 40.0f, 3.0f), 4.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (hzToText)));
        lfo1->addChild (std::make_unique<BoolParam> (makeID (pid::lfo1Sync), "LFO 1 Tempo Sync", false));
        lfo1->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::lfo1Div), "LFO 1 Division", choices::syncDivision(), 6));
        lfo1->addChild (std::make_unique<FloatParam> (
            makeID (pid::lfo1Delay), "LFO 1 Delay", skewedRange (0.0f, 5000.0f, 250.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (msToText)));
        lfo1->addChild (std::make_unique<BoolParam> (makeID (pid::lfo1KeySync), "LFO 1 Key Sync", true));
        lfos->addChild (std::move (lfo1));

        auto lfo2 = std::make_unique<juce::AudioProcessorParameterGroup> ("lfo2", "LFO 2", "|");
        lfo2->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::lfo2Wave), "LFO 2 Wave", choices::lfoWave(), static_cast<int> (LfoWave::sine)));
        lfo2->addChild (std::make_unique<FloatParam> (
            makeID (pid::lfo2Rate), "LFO 2 Rate", skewedRange (0.01f, 40.0f, 3.0f), 1.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (hzToText)));
        lfo2->addChild (std::make_unique<BoolParam> (makeID (pid::lfo2Sync), "LFO 2 Tempo Sync", false));
        lfo2->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::lfo2Div), "LFO 2 Division", choices::syncDivision(), 5));
        lfos->addChild (std::move (lfo2));

        layout.add (std::move (lfos));
    }

    // ---------------------------------------------------------- mod matrix
    {
        auto mods = std::make_unique<juce::AudioProcessorParameterGroup> ("modmatrix", "Mod Matrix", "|");
        for (int i = 0; i < kNumModSlots; ++i)
            addModSlot (*mods, i);
        layout.add (std::move (mods));
    }

    // ------------------------------------------------------------- sequencer
    {
        auto seq = std::make_unique<juce::AudioProcessorParameterGroup> ("sequencer", "Sequencer", "|");

        seq->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::seqMode), "Seq Mode", choices::seqMode(), 0));
        seq->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::seqDirection), "Seq Direction", choices::seqDirection(), 0));
        seq->addChild (std::make_unique<IntParam> (
            makeID (pid::seqLength), "Seq Length", 1, kNumSeqSteps, kNumSeqSteps));
        seq->addChild (std::make_unique<ChoiceParam> (
            makeID (pid::seqDiv), "Seq Rate", choices::syncDivision(), 7));
        seq->addChild (std::make_unique<IntParam> (
            makeID (pid::seqOctave), "Seq Octave", -2, 2, 0,
            juce::AudioParameterIntAttributes().withStringFromValueFunction (signedIntToText)));
        seq->addChild (std::make_unique<FloatParam> (
            makeID (pid::seqGateScale), "Seq Gate Scale", linearRange (0.1f, 2.0f), 1.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (percentToText)));
        seq->addChild (std::make_unique<IntParam> (
            makeID (pid::seqRootNote), "Seq Root Note", 0, 127, 60,
            juce::AudioParameterIntAttributes().withStringFromValueFunction (noteNumberToText)));

        for (int i = 0; i < kNumSeqSteps; ++i)
            addStep (*seq, i);

        layout.add (std::move (seq));
    }

    return layout;
}

} // namespace vs
