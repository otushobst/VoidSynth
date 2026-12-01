#pragma once

#include "GUI/Widgets.h"
#include <functional>

namespace vs::gui
{

/** One step: note lane, velocity, gate, curve and an enable bar.

    The curve lane has no effect on the note at all — it is a modulation source
    published to the matrix, which is what turns the sequencer from a note
    source into a patchable one. */
class StepColumn final : public juce::Component
{
public:
    StepColumn (APVTS& state, int index);

    void paint (juce::Graphics&) override;
    void resized() override;

    void setPlaying (bool shouldBePlaying);

private:
    int stepIndex;
    bool playing = false;

    juce::Label numberLabel;
    juce::Label noteLabel;

    juce::Slider noteSlider;
    juce::Slider velocitySlider;
    juce::Slider gateSlider;
    juce::Slider curveSlider;

    std::unique_ptr<APVTS::SliderAttachment> noteAttachment, velocityAttachment,
                                             gateAttachment, curveAttachment;
    std::unique_ptr<LedToggle> enableLed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StepColumn)
};

// ---------------------------------------------------------------------------

class SequencerPanel final : public juce::Component,
                             private juce::Timer
{
public:
    /** @param stepProvider returns the running step, or -1 when stopped. */
    SequencerPanel (APVTS& state, std::function<int()> stepProvider);
    ~SequencerPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    std::function<int()> currentStepProvider;
    int shownStep = -1;

    ChoiceStrip modeStrip;
    ChoiceStrip directionStrip;
    ChoiceCombo rateBox;
    KnobControl lengthKnob, octaveKnob, gateKnob, rootKnob;

    juce::Label modeCaption, directionCaption, rateCaption;
    juce::OwnedArray<StepColumn> columns;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequencerPanel)
};

} // namespace vs::gui
