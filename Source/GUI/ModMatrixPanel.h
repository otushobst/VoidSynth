#pragma once

#include "GUI/Widgets.h"
#include <memory>
#include <vector>

namespace vs::gui
{

/** Horizontal bar bound to a float parameter, with the value shown beside it.
    Used where a knob would be too tall — matrix rows, sequencer lanes. */
class BarControl final : public juce::Component
{
public:
    BarControl (APVTS& state, const juce::String& parameterID, juce::Colour accent,
                int textBoxWidth = 50);

    void resized() override;

private:
    juce::Slider slider;
    std::unique_ptr<APVTS::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarControl)
};

// ---------------------------------------------------------------------------

/** The eight modulation buses: source, destination, amount and a scale input
    that modulates the amount itself. */
class ModMatrixPanel final : public juce::Component
{
public:
    explicit ModMatrixPanel (APVTS& state);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        std::unique_ptr<ChoiceCombo> source;
        std::unique_ptr<ChoiceCombo> dest;
        std::unique_ptr<BarControl>  amount;
        std::unique_ptr<ChoiceCombo> scale;
    };

    std::vector<Row> rows;
    juce::Label sourceCaption, destCaption, amountCaption, scaleCaption;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModMatrixPanel)
};

} // namespace vs::gui
