#pragma once

#include "DSP/Voice.h"
#include "DSP/StepSequencer.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

namespace vs
{

/** Voice allocator, global modulation and sequencer clock.

    The engine renders in segments split at every MIDI and sequencer event, so
    note timing is sample accurate regardless of the host's buffer size. */
class SynthEngine
{
public:
    SynthEngine();

    void prepare (double sampleRate, int maximumBlockSize);
    void reset();

    /** The processor fills this once per block, before processBlock. */
    GlobalParamSnapshot& parameters() noexcept { return snapshot; }
    ModMatrix&           modMatrix() noexcept  { return matrix; }
    StepSequencer&       sequencer() noexcept  { return seq; }

    void setTransport (bool playing, double ppqPosition, double bpm) noexcept;

    void processBlock (juce::AudioBuffer<float>& output, juce::MidiBuffer& midi);

    int getActiveVoiceCount() const noexcept;
    int getSequencerStep() const noexcept { return seq.getCurrentStep(); }

private:
    void handleMidiMessage (const juce::MidiMessage& message);
    void applySequencerEvent (const StepSequencer::Event& event);

    void engineNoteOn (int midiNote, float velocity);
    void engineNoteOff (int midiNote);
    void releaseVoicesForNote (int midiNote);
    void allNotesOff (bool immediately);

    Voice* findVoiceFor (int midiNote) noexcept;

    void renderSegment (int startSample, int numSamples);
    void renderVoices (int startSample, int numSamples);

    double sampleRate = 44100.0;

    GlobalParamSnapshot snapshot;
    SharedModValues     sharedMod;
    ModMatrix           matrix;
    StepSequencer       seq;

    std::array<Voice, (size_t) kMaxVoices> voices;
    std::uint64_t noteCounter = 0;

    LFO   lfo2;
    int   lfo2SampleCounter = 0;
    float lfo2RateMod = 0.0f;

    juce::AudioBuffer<float> renderBuffer;

    // keyboard state
    std::array<bool, 128> keyDown {};
    std::array<bool, 128> sustained {};
    bool sustainPedalDown = false;
    double lastPlayedNote = -1.0;
    int heldKeyCount = 0;

    juce::Array<StepSequencer::Event> seqEvents;
    juce::Array<StepSequencer::Event> immediateEvents;
};

} // namespace vs
