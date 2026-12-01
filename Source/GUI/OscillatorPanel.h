#pragma once

#include "GUI/Widgets.h"

namespace vs::gui
{

/** One oscillator slot. The shape and mod knobs are relabelled when the slot
    type changes, because "pulse width" and "FM ratio" are the same control
    only in the sense that a Thor slot is the same slot. */
class OscillatorPanel final : public ModulePanel
{
public:
    OscillatorPanel (APVTS& state, int slotIndex);

protected:
    void layoutContent (juce::Rectangle<int> area) override;

private:
    void applyType (int typeIndex);

    ChoiceStrip typeStrip;
    ChoiceStrip waveStrip;
    KnobControl octaveKnob, semiKnob, fineKnob;
    KnobControl shapeKnob, modKnob, levelKnob;
    KnobControl panKnob, syncKnob;
    ParamToggle keyTrackToggle;

    std::unique_ptr<juce::ParameterAttachment> typeAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OscillatorPanel)
};

} // namespace vs::gui
