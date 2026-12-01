#pragma once

#include "Parameters/ParamIDs.h"
#include "DSP/DSPUtils.h"
#include <juce_core/juce_core.h>
#include <array>
#include <vector>

namespace vs
{

/** Monophonic 16-step sequencer in the Thor mould.

    Each step carries a note offset, velocity, gate length and a free "curve"
    value that is published as a modulation source — so the same pattern that
    plays the notes can also sweep a filter or an oscillator shape.

    The sequencer emits note events rather than driving voices itself, which
    keeps it independent of the voice allocator and makes it testable. */
class StepSequencer
{
public:
    struct Step
    {
        bool  enabled  = true;
        int   note     = 0;      // semitone offset from the played / root note
        float velocity = 0.8f;   // 0..1
        float gate     = 0.5f;   // fraction of the step, >1 ties into the next
        float curve    = 0.0f;   // -1..1, exported as a mod source
    };

    struct Event
    {
        /** `stepAdvance` carries no note. It exists so the curve and velocity
            lanes change at the exact sample the step changes, including on
            muted steps — those lanes are modulation in their own right. */
        enum class Type { stepAdvance, noteOn, noteOff };

        Type  type = Type::stepAdvance;
        int   sampleOffset = 0;
        int   note = 60;
        float velocity = 0.8f;
        int   stepIndex = 0;
        float curve = 0.0f;         // curve lane of stepIndex, -1..1
        float stepVelocity = 0.8f;  // velocity lane of stepIndex, 0..1
    };

    void prepare (double sampleRate);
    void reset() noexcept;

    // --- configuration, safe to call every block -------------------------
    void setMode (SeqMode newMode) noexcept;
    void setDirection (SeqDirection newDirection) noexcept    { direction = newDirection; }
    void setLength (int numSteps) noexcept;
    void setBeatsPerStep (double beats) noexcept;
    void setTempo (double bpm) noexcept;
    void setOctaveShift (int octaves) noexcept                { octaveShift = octaves; }
    void setRootNote (int midiNote) noexcept                  { rootNote = midiNote; }
    void setGateScale (float scale) noexcept                  { gateScale = scale; }
    void setStep (int index, const Step& step) noexcept;

    /** Host transport state for the current block. */
    void setTransport (bool playing, double ppqPosition) noexcept;

    // --- keyboard interaction --------------------------------------------
    /** @returns true if the sequencer took ownership of the note, meaning the
                 caller must not play it directly. */
    bool keyPressed (int midiNote, float velocity, juce::Array<Event>& events);
    void keyReleased (int midiNote, juce::Array<Event>& events);

    /** True when incoming notes drive the sequencer instead of the keyboard. */
    bool consumesKeyboard() const noexcept
    {
        return mode == SeqMode::keyTrigger || mode == SeqMode::step;
    }

    bool isEnabled() const noexcept { return mode != SeqMode::off; }

    /** Generates all note events that fall inside this block. */
    void process (int numSamples, juce::Array<Event>& events);

    // --- published state --------------------------------------------------
    int   getCurrentStep() const noexcept     { return currentIndex; }
    float getCurrentCurve() const noexcept    { return currentCurve; }
    float getCurrentVelocity() const noexcept { return currentVelocity; }
    bool  isRunning() const noexcept          { return running; }

private:
    void triggerStep (int sampleOffset, juce::Array<Event>& events);
    void releaseActiveNote (int sampleOffset, juce::Array<Event>& events);
    void advanceIndex() noexcept;
    void recalculateStepLength() noexcept;
    void startFromBeginning() noexcept;

    double sampleRate = 44100.0;
    double tempoBpm = 120.0;
    double beatsPerStep = 0.25;
    double samplesPerStep = 5512.5;

    SeqMode      mode = SeqMode::off;
    SeqDirection direction = SeqDirection::forward;
    int   length = kNumSeqSteps;
    int   octaveShift = 0;
    int   rootNote = 60;
    float gateScale = 1.0f;

    std::array<Step, (size_t) kNumSeqSteps> steps {};

    bool   running = false;
    double samplesUntilStep = 0.0;
    int    currentIndex = 0;
    int    pendingIndex = 0;        // index to use on the next trigger, -1 = advance
    int    pendulumDirection = 1;

    // the note currently sounding, so its note-off carries the right number
    bool  noteActive = false;
    int   activeNote = 60;
    double gateSamplesRemaining = 0.0;

    float currentCurve = 0.0f;
    float currentVelocity = 0.0f;

    // keyboard state for key-trigger and step modes
    std::vector<int> heldKeys;
    int   transposeNote = 60;
    float keyVelocity = 0.8f;

    bool   transportPlaying = false;
    bool   wasTransportPlaying = false;
    double transportPpq = 0.0;

    dsp::WhiteNoise rng { 0xC0FFEEu };
};

} // namespace vs
