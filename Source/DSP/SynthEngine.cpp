#include "DSP/SynthEngine.h"
#include <limits>

namespace vs
{

SynthEngine::SynthEngine()
{
    seqEvents.ensureStorageAllocated (64);
    immediateEvents.ensureStorageAllocated (16);
}

void SynthEngine::prepare (double newSampleRate, int maximumBlockSize)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;

    for (auto& voice : voices)
        voice.prepare (sampleRate);

    lfo2.prepare (sampleRate, kControlBlockSize);
    seq.prepare (sampleRate);

    // Sized generously so a host that occasionally overshoots its declared
    // block size does not force an allocation on the audio thread.
    renderBuffer.setSize (2, juce::jmax (8192, maximumBlockSize * 2), false, false, true);

    reset();
}

void SynthEngine::reset()
{
    for (auto& voice : voices)
        voice.reset();

    lfo2.reset();
    lfo2SampleCounter = 0;
    lfo2RateMod = 0.0f;

    seq.reset();

    keyDown.fill (false);
    sustained.fill (false);
    sustainPedalDown = false;
    lastPlayedNote = -1.0;
    heldKeyCount = 0;

    sharedMod = {};
    renderBuffer.clear();
}

void SynthEngine::setTransport (bool playing, double ppqPosition, double bpm) noexcept
{
    seq.setTransport (playing, ppqPosition);
    seq.setTempo (bpm);
}

int SynthEngine::getActiveVoiceCount() const noexcept
{
    int count = 0;
    for (const auto& voice : voices)
        if (voice.isActive())
            ++count;

    return count;
}

// ---------------------------------------------------------------------------
// Voice allocation
// ---------------------------------------------------------------------------

Voice* SynthEngine::findVoiceFor (int midiNote) noexcept
{
    const int poly = juce::jlimit (1, kMaxVoices, snapshot.polyphony);

    // Retriggering the same note reuses its voice, which avoids stacking
    // identical notes when a sequencer and the keyboard overlap.
    for (int i = 0; i < poly; ++i)
        if (voices[(size_t) i].isActive() && voices[(size_t) i].getNote() == midiNote)
            return &voices[(size_t) i];

    for (int i = 0; i < poly; ++i)
        if (! voices[(size_t) i].isActive())
            return &voices[(size_t) i];

    // Prefer the quietest voice that is already fading out.
    Voice* quietest = nullptr;
    float lowestLevel = std::numeric_limits<float>::max();

    for (int i = 0; i < poly; ++i)
    {
        auto& voice = voices[(size_t) i];
        if (voice.isReleasing() && voice.getLevel() < lowestLevel)
        {
            lowestLevel = voice.getLevel();
            quietest = &voice;
        }
    }

    if (quietest != nullptr)
        return quietest;

    // Otherwise take the oldest. Restarting an active voice is continuous in
    // both phase and envelope level, so this does not click.
    Voice* oldest = &voices[0];
    for (int i = 1; i < poly; ++i)
        if (voices[(size_t) i].getOrder() < oldest->getOrder())
            oldest = &voices[(size_t) i];

    return oldest;
}

void SynthEngine::engineNoteOn (int midiNote, float velocity)
{
    double glideFrom = -1.0;

    if (snapshot.glideMode != GlideMode::off && lastPlayedNote >= 0.0)
    {
        const bool legatoSatisfied = snapshot.glideMode == GlideMode::always
                                   || heldKeyCount > 0;
        if (legatoSatisfied)
            glideFrom = lastPlayedNote;
    }

    if (auto* voice = findVoiceFor (midiNote))
        voice->startNote (midiNote, velocity, glideFrom, ++noteCounter);

    lastPlayedNote = (double) midiNote;
}

void SynthEngine::releaseVoicesForNote (int midiNote)
{
    for (auto& voice : voices)
        if (voice.isActive() && voice.getNote() == midiNote && ! voice.isReleasing())
            voice.stopNote();
}

void SynthEngine::engineNoteOff (int midiNote)
{
    if (sustainPedalDown)
    {
        sustained[(size_t) midiNote] = true;
        return;
    }

    releaseVoicesForNote (midiNote);
}

void SynthEngine::allNotesOff (bool immediately)
{
    for (auto& voice : voices)
    {
        if (immediately)
            voice.reset();
        else if (voice.isActive())
            voice.stopNote();
    }

    keyDown.fill (false);
    sustained.fill (false);
    heldKeyCount = 0;
}

// ---------------------------------------------------------------------------
// MIDI
// ---------------------------------------------------------------------------

void SynthEngine::handleMidiMessage (const juce::MidiMessage& message)
{
    immediateEvents.clearQuick();

    if (message.isNoteOn())
    {
        const int note = message.getNoteNumber();
        const float velocity = message.getFloatVelocity();

        if (! keyDown[(size_t) note])
        {
            // heldKeyCount is read by the glide logic before the new key counts.
            if (seq.consumesKeyboard())
                seq.keyPressed (note, velocity, immediateEvents);
            else
                engineNoteOn (note, velocity);

            keyDown[(size_t) note] = true;
            sustained[(size_t) note] = false;
            ++heldKeyCount;
        }
        else if (! seq.consumesKeyboard())
        {
            engineNoteOn (note, velocity);
        }
    }
    else if (message.isNoteOff())
    {
        const int note = message.getNoteNumber();

        if (keyDown[(size_t) note])
        {
            keyDown[(size_t) note] = false;
            heldKeyCount = juce::jmax (0, heldKeyCount - 1);

            if (seq.consumesKeyboard())
                seq.keyReleased (note, immediateEvents);
            else
                engineNoteOff (note);
        }
    }
    else if (message.isPitchWheel())
    {
        sharedMod.pitchBend = juce::jlimit (-1.0f, 1.0f,
                                            (float) (message.getPitchWheelValue() - 8192) / 8192.0f);
    }
    else if (message.isChannelPressure())
    {
        sharedMod.aftertouch = (float) message.getChannelPressureValue() / 127.0f;
    }
    else if (message.isAftertouch())
    {
        const float value = (float) message.getAfterTouchValue() / 127.0f;
        for (auto& voice : voices)
            if (voice.isActive() && voice.getNote() == message.getNoteNumber())
                voice.setAftertouch (value);
    }
    else if (message.isController())
    {
        const int cc = message.getControllerNumber();
        const float value = (float) message.getControllerValue() / 127.0f;

        if (cc == 1)
        {
            sharedMod.modWheel = value;
        }
        else if (cc == 11)
        {
            sharedMod.expression = value;
        }
        else if (cc == 64)
        {
            const bool down = message.getControllerValue() >= 64;

            if (sustainPedalDown && ! down)
            {
                for (int note = 0; note < 128; ++note)
                {
                    if (sustained[(size_t) note] && ! keyDown[(size_t) note])
                        releaseVoicesForNote (note);

                    sustained[(size_t) note] = false;
                }
            }

            sustainPedalDown = down;
        }
        else if (message.isAllNotesOff())
        {
            allNotesOff (false);
        }
        else if (message.isAllSoundOff())
        {
            allNotesOff (true);
        }
    }

    for (const auto& event : immediateEvents)
        applySequencerEvent (event);
}

void SynthEngine::applySequencerEvent (const StepSequencer::Event& event)
{
    switch (event.type)
    {
        case StepSequencer::Event::Type::stepAdvance:
            // Applied between render segments, so the lanes step exactly where
            // the sequencer says they do.
            sharedMod.seqCurve = event.curve;
            sharedMod.seqVelocity = event.stepVelocity;
            break;

        case StepSequencer::Event::Type::noteOn:
            engineNoteOn (event.note, event.velocity);
            break;

        case StepSequencer::Event::Type::noteOff:
            releaseVoicesForNote (event.note);
            break;
    }
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

void SynthEngine::renderVoices (int startSample, int numSamples)
{
    if (numSamples <= 0)
        return;

    LfoSettings lfo2Settings = snapshot.lfo2;
    lfo2Settings.keySync = false;
    lfo2Settings.frequencyHz *= std::exp2 ((double) lfo2RateMod * 2.0);
    lfo2.setSettings (lfo2Settings);

    // Step the global LFO on a sample counter so its rate stays correct no
    // matter how the block was split up by events.
    lfo2SampleCounter += numSamples;
    while (lfo2SampleCounter >= kControlBlockSize)
    {
        lfo2SampleCounter -= kControlBlockSize;
        sharedMod.lfo2 = lfo2.process();
    }

    auto* left = renderBuffer.getWritePointer (0);
    auto* right = renderBuffer.getWritePointer (1);

    for (auto& voice : voices)
        voice.render (snapshot, sharedMod, matrix, left, right, startSample, numSamples);
}

void SynthEngine::renderSegment (int startSample, int numSamples)
{
    if (numSamples <= 0)
        return;

    seqEvents.clearQuick();
    seq.process (numSamples, seqEvents);

    int lastOffset = 0;

    for (const auto& event : seqEvents)
    {
        const int offset = juce::jlimit (0, numSamples, event.sampleOffset);

        if (offset > lastOffset)
        {
            renderVoices (startSample + lastOffset, offset - lastOffset);
            lastOffset = offset;
        }

        applySequencerEvent (event);
    }

    if (lastOffset < numSamples)
        renderVoices (startSample + lastOffset, numSamples - lastOffset);
}

void SynthEngine::processBlock (juce::AudioBuffer<float>& output, juce::MidiBuffer& midi)
{
    const int numSamples = output.getNumSamples();

    if (numSamples <= 0)
        return;

    if (renderBuffer.getNumSamples() < numSamples)
        renderBuffer.setSize (2, numSamples, false, false, true);

    renderBuffer.clear (0, numSamples);

    // With the sequencer off, its lanes are not a held value — they are absent.
    if (! seq.isEnabled())
    {
        sharedMod.seqCurve = 0.0f;
        sharedMod.seqVelocity = 0.0f;
    }

    // Global modulation only sees sources that exist outside a voice; this is
    // what lets the matrix drive the global LFO's own rate.
    {
        ModSourceValues globalSources;
        globalSources.clear();
        globalSources[ModSource::lfo2]        = sharedMod.lfo2;
        globalSources[ModSource::modWheel]    = sharedMod.modWheel;
        globalSources[ModSource::pitchBend]   = sharedMod.pitchBend;
        globalSources[ModSource::aftertouch]  = sharedMod.aftertouch;
        globalSources[ModSource::expression]  = sharedMod.expression;
        globalSources[ModSource::seqCurve]    = sharedMod.seqCurve;
        globalSources[ModSource::seqVelocity] = sharedMod.seqVelocity;

        ModDestValues globalDests;
        globalDests.clear();
        matrix.apply (globalSources, globalDests);
        lfo2RateMod = globalDests[ModDest::lfo2Rate];
    }

    int lastOffset = 0;

    for (const auto metadata : midi)
    {
        const int offset = juce::jlimit (0, numSamples, metadata.samplePosition);

        if (offset > lastOffset)
        {
            renderSegment (lastOffset, offset - lastOffset);
            lastOffset = offset;
        }

        handleMidiMessage (metadata.getMessage());
    }

    if (lastOffset < numSamples)
        renderSegment (lastOffset, numSamples - lastOffset);

    // --- output ---------------------------------------------------------
    const float masterGain = snapshot.masterGain;
    renderBuffer.applyGain (0, numSamples, masterGain);

    const int numOutputChannels = output.getNumChannels();

    if (numOutputChannels >= 2)
    {
        output.copyFrom (0, 0, renderBuffer, 0, 0, numSamples);
        output.copyFrom (1, 0, renderBuffer, 1, 0, numSamples);

        for (int channel = 2; channel < numOutputChannels; ++channel)
            output.clear (channel, 0, numSamples);
    }
    else if (numOutputChannels == 1)
    {
        output.copyFrom (0, 0, renderBuffer, 0, 0, numSamples);
        output.addFrom (0, 0, renderBuffer, 1, 0, numSamples);
        output.applyGain (0, 0, numSamples, 0.5f);
    }
}

} // namespace vs
