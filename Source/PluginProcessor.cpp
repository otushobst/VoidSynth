#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters/ParameterLayout.h"

namespace vs
{

namespace
{
    inline bool  toBool  (const std::atomic<float>* p) noexcept { return p != nullptr && p->load() >= 0.5f; }
    inline float toFloat (const std::atomic<float>* p) noexcept { return p != nullptr ? p->load() : 0.0f; }
    inline int   toInt   (const std::atomic<float>* p) noexcept { return p != nullptr ? juce::roundToInt (p->load()) : 0; }

    template <typename EnumType>
    inline EnumType toEnum (const std::atomic<float>* p, EnumType count) noexcept
    {
        const int index = juce::jlimit (0, (int) count - 1, toInt (p));
        return (EnumType) index;
    }

    /** Hz for a tempo-synced rate: one cycle every `beats` quarter notes. */
    inline double syncedRateHz (double beats, double bpm) noexcept
    {
        const double seconds = juce::jmax (1.0e-4, beats * 60.0 / juce::jmax (1.0, bpm));
        return 1.0 / seconds;
    }
}

VoidSynthProcessor::VoidSynthProcessor()
    : juce::AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VoidSynth", createParameterLayout())
{
    cacheParameterPointers();
}

void VoidSynthProcessor::cacheParameterPointers()
{
    const auto raw = [this] (const juce::String& id)
    {
        auto* pointer = apvts.getRawParameterValue (id);
        jassert (pointer != nullptr);   // id typo, or the layout and cache drifted apart
        return pointer;
    };

    globalPointers.masterVolume  = raw (pid::masterVolume);
    globalPointers.polyphony     = raw (pid::polyphony);
    globalPointers.glideMode     = raw (pid::glideMode);
    globalPointers.glideTime     = raw (pid::glideTime);
    globalPointers.bendRange     = raw (pid::bendRange);
    globalPointers.velSensAmp    = raw (pid::velSensAmp);
    globalPointers.filterRouting = raw (pid::filterRouting);
    globalPointers.filterBalance = raw (pid::filterBalance);
    globalPointers.shaperOn      = raw (pid::shaperOn);
    globalPointers.shaperDrive   = raw (pid::shaperDrive);

    globalPointers.seqMode      = raw (pid::seqMode);
    globalPointers.seqDirection = raw (pid::seqDirection);
    globalPointers.seqLength    = raw (pid::seqLength);
    globalPointers.seqDiv       = raw (pid::seqDiv);
    globalPointers.seqOctave    = raw (pid::seqOctave);
    globalPointers.seqGateScale = raw (pid::seqGateScale);
    globalPointers.seqRootNote  = raw (pid::seqRootNote);

    ampEnvPointers    = { raw (pid::ampAttack), raw (pid::ampDecay), raw (pid::ampSustain), raw (pid::ampRelease) };
    filterEnvPointers = { raw (pid::fltAttack), raw (pid::fltDecay), raw (pid::fltSustain), raw (pid::fltRelease) };
    modEnvPointers    = { raw (pid::modAttack), raw (pid::modDecay), raw (pid::modSustain), raw (pid::modRelease) };

    lfo1Pointers.wave     = raw (pid::lfo1Wave);
    lfo1Pointers.rate     = raw (pid::lfo1Rate);
    lfo1Pointers.sync     = raw (pid::lfo1Sync);
    lfo1Pointers.division = raw (pid::lfo1Div);
    lfo1Pointers.delay    = raw (pid::lfo1Delay);
    lfo1Pointers.keySync  = raw (pid::lfo1KeySync);

    lfo2Pointers.wave     = raw (pid::lfo2Wave);
    lfo2Pointers.rate     = raw (pid::lfo2Rate);
    lfo2Pointers.sync     = raw (pid::lfo2Sync);
    lfo2Pointers.division = raw (pid::lfo2Div);

    for (int i = 0; i < kNumOscillators; ++i)
    {
        using namespace pid::oscParam;
        auto& p = oscPointers[(size_t) i];
        p.enabled   = raw (pid::osc (i, on));
        p.type      = raw (pid::osc (i, type));
        p.wave      = raw (pid::osc (i, wave));
        p.octave    = raw (pid::osc (i, octave));
        p.semi      = raw (pid::osc (i, semi));
        p.fine      = raw (pid::osc (i, fine));
        p.shape     = raw (pid::osc (i, shape));
        p.modAmount = raw (pid::osc (i, modAmt));
        p.sync      = raw (pid::osc (i, syncAmount));
        p.level     = raw (pid::osc (i, level));
        p.pan       = raw (pid::osc (i, pan));
        p.keyTrack  = raw (pid::osc (i, keyTrack));
    }

    for (int i = 0; i < kNumFilters; ++i)
    {
        using namespace pid::filterParam;
        auto& p = filterPointers[(size_t) i];
        p.enabled   = raw (pid::filter (i, on));
        p.type      = raw (pid::filter (i, type));
        p.cutoff    = raw (pid::filter (i, cutoff));
        p.resonance = raw (pid::filter (i, reso));
        p.drive     = raw (pid::filter (i, drive));
        p.envAmount = raw (pid::filter (i, envAmt));
        p.keyTrack  = raw (pid::filter (i, keyTrack));
    }

    for (int i = 0; i < kNumModSlots; ++i)
    {
        using namespace pid::modParam;
        auto& p = modPointers[(size_t) i];
        p.source = raw (pid::mod (i, source));
        p.dest   = raw (pid::mod (i, dest));
        p.amount = raw (pid::mod (i, amount));
        p.scale  = raw (pid::mod (i, scale));
    }

    for (int i = 0; i < kNumSeqSteps; ++i)
    {
        using namespace pid::stepParam;
        auto& p = stepPointers[(size_t) i];
        p.enabled  = raw (pid::step (i, on));
        p.note     = raw (pid::step (i, note));
        p.velocity = raw (pid::step (i, vel));
        p.gate     = raw (pid::step (i, gate));
        p.curve    = raw (pid::step (i, curve));
    }
}

void VoidSynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
}

void VoidSynthProcessor::releaseResources()
{
}

bool VoidSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::stereo()
        || output == juce::AudioChannelSet::mono();
}

void VoidSynthProcessor::updateSnapshot (double bpm)
{
    auto& s = engine.parameters();

    const float masterDb = toFloat (globalPointers.masterVolume);
    s.masterGain    = masterDb <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (masterDb);
    s.polyphony     = juce::jlimit (1, kMaxVoices, toInt (globalPointers.polyphony));
    s.glideMode     = toEnum (globalPointers.glideMode, GlideMode::numModes);
    s.glideTimeMs   = toFloat (globalPointers.glideTime);
    s.bendRange     = toInt (globalPointers.bendRange);
    s.velSensAmp    = toFloat (globalPointers.velSensAmp);
    s.routing       = toEnum (globalPointers.filterRouting, FilterRouting::numRoutings);
    s.filterBalance = toFloat (globalPointers.filterBalance);
    s.shaperOn      = toBool (globalPointers.shaperOn);
    s.shaperDrive   = toFloat (globalPointers.shaperDrive);

    const auto readEnvelope = [] (const EnvPointers& p)
    {
        EnvelopeSettings e;
        e.attackMs  = toFloat (p.attack);
        e.decayMs   = toFloat (p.decay);
        e.sustain   = toFloat (p.sustain);
        e.releaseMs = toFloat (p.release);
        return e;
    };

    s.ampEnv    = readEnvelope (ampEnvPointers);
    s.filterEnv = readEnvelope (filterEnvPointers);
    s.modEnv    = readEnvelope (modEnvPointers);

    const auto divisions = choices::syncDivisionBeats();

    const auto readLfo = [&divisions, bpm] (const LfoPointers& p)
    {
        LfoSettings l;
        l.wave = toEnum (p.wave, LfoWave::numWaves);

        if (toBool (p.sync))
        {
            const int index = juce::jlimit (0, (int) divisions.size() - 1, toInt (p.division));
            l.frequencyHz = syncedRateHz (divisions[(size_t) index], bpm);
        }
        else
        {
            l.frequencyHz = (double) toFloat (p.rate);
        }

        l.delayMs = p.delay != nullptr ? toFloat (p.delay) : 0.0f;
        l.keySync = p.keySync != nullptr ? toBool (p.keySync) : false;
        return l;
    };

    s.lfo1 = readLfo (lfo1Pointers);
    s.lfo2 = readLfo (lfo2Pointers);

    for (int i = 0; i < kNumOscillators; ++i)
    {
        const auto& p = oscPointers[(size_t) i];
        auto& o = s.osc[(size_t) i];

        o.enabled   = toBool (p.enabled);
        o.type      = toEnum (p.type, OscType::numTypes);
        o.wave      = toEnum (p.wave, OscWave::numWaves);
        o.octave    = toInt (p.octave);
        o.semi      = toInt (p.semi);
        o.fineCents = toFloat (p.fine);
        o.shape     = toFloat (p.shape);
        o.modAmount = toFloat (p.modAmount);
        o.sync      = toFloat (p.sync);
        o.level     = toFloat (p.level);
        o.pan       = toFloat (p.pan);
        o.keyTrack  = toBool (p.keyTrack);
    }

    for (int i = 0; i < kNumFilters; ++i)
    {
        const auto& p = filterPointers[(size_t) i];
        auto& f = s.filter[(size_t) i];

        f.enabled   = toBool (p.enabled);
        f.type      = toEnum (p.type, FilterType::numTypes);
        f.cutoffHz  = toFloat (p.cutoff);
        f.resonance = toFloat (p.resonance);
        f.drive     = toFloat (p.drive);
        f.envAmount = toFloat (p.envAmount);
        f.keyTrack  = toFloat (p.keyTrack);
    }

    auto& matrix = engine.modMatrix();
    for (int i = 0; i < kNumModSlots; ++i)
    {
        const auto& p = modPointers[(size_t) i];

        ModSlotConfig config;
        config.source = toEnum (p.source, ModSource::numSources);
        config.dest   = toEnum (p.dest, ModDest::numDests);
        config.amount = toFloat (p.amount);
        config.scale  = toEnum (p.scale, ModSource::numSources);

        matrix.setSlot (i, config);
    }

    auto& sequencer = engine.sequencer();
    sequencer.setMode (toEnum (globalPointers.seqMode, SeqMode::numModes));
    sequencer.setDirection (toEnum (globalPointers.seqDirection, SeqDirection::numDirections));
    sequencer.setLength (toInt (globalPointers.seqLength));
    sequencer.setOctaveShift (toInt (globalPointers.seqOctave));
    sequencer.setRootNote (toInt (globalPointers.seqRootNote));
    sequencer.setGateScale (toFloat (globalPointers.seqGateScale));

    {
        const int index = juce::jlimit (0, (int) divisions.size() - 1, toInt (globalPointers.seqDiv));
        sequencer.setBeatsPerStep (divisions[(size_t) index]);
    }

    for (int i = 0; i < kNumSeqSteps; ++i)
    {
        const auto& p = stepPointers[(size_t) i];

        StepSequencer::Step step;
        step.enabled  = toBool (p.enabled);
        step.note     = toInt (p.note);
        step.velocity = toFloat (p.velocity);
        step.gate     = toFloat (p.gate);
        step.curve    = toFloat (p.curve);

        sequencer.setStep (i, step);
    }
}

void VoidSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    // Notes played on the editor's keyboard join the host's MIDI before the
    // engine reads it, so they go through exactly the same path.
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);

    double bpm = 120.0;
    double ppqPosition = 0.0;
    bool transportPlaying = false;

    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            if (const auto hostBpm = position->getBpm())
                bpm = *hostBpm;

            if (const auto ppq = position->getPpqPosition())
                ppqPosition = *ppq;

            transportPlaying = position->getIsPlaying();
        }
    }

    updateSnapshot (bpm);
    engine.setTransport (transportPlaying, ppqPosition, bpm);
    engine.processBlock (buffer, midi);

    displayTempo.store (bpm);
    displayVoices.store (engine.getActiveVoiceCount());
    displayStep.store (engine.sequencer().isRunning() ? engine.getSequencerStep() : -1);
}

juce::AudioProcessorEditor* VoidSynthProcessor::createEditor()
{
    return new VoidSynthEditor (*this);
}

void VoidSynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void VoidSynthProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

} // namespace vs

// ---------------------------------------------------------------------------
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new vs::VoidSynthProcessor();
}
