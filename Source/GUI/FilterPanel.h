#pragma once

#include "GUI/Widgets.h"
#include "Parameters/ParamIDs.h"

namespace vs::gui

{

/** Idealised magnitude response for the slot's current type, cutoff and
    resonance. It is a drawing, not a measurement — enough to show what the
    filter is doing without an analyser's cost. */
class FilterResponseDisplay final : public juce::Component
{
public:
    FilterResponseDisplay (APVTS& state, int slotIndex, juce::Colour accent);

    void paint (juce::Graphics&) override;

private:
    float magnitudeAt (double frequency) const;

    juce::Colour accentColour;
    FilterType type = FilterType::ladderLP24;
    float cutoff = 1000.0f;
    float resonance = 0.0f;

    std::unique_ptr<juce::ParameterAttachment> typeAttachment, cutoffAttachment, resoAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterResponseDisplay)
};

// ---------------------------------------------------------------------------

class FilterPanel final : public ModulePanel
{
public:
    FilterPanel (APVTS& state, int slotIndex);

protected:
    void layoutContent (juce::Rectangle<int> area) override;

private:
    ChoiceCombo typeBox;
    FilterResponseDisplay response;
    KnobControl cutoffKnob, resoKnob, driveKnob;
    KnobControl envKnob, keyTrackKnob;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterPanel)
};

} // namespace vs::gui
