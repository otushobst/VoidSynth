#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "GUI/VoidLookAndFeel.h"
#include <memory>

namespace vs::gui
{

using APVTS = juce::AudioProcessorValueTreeState;

/** Dim, letter-spaced caption in the panel's label colour. */
void styleCaption (juce::Label& label, float height,
                   juce::Justification justification = juce::Justification::centred,
                   juce::Colour colour = juce::Colour (colours::labelDim));

// ---------------------------------------------------------------------------

/** Rotary control with its name underneath and a live value readout below
    that, formatted by the parameter itself. */
class KnobControl final : public juce::Component
{
public:
    enum class Size { small, medium, large };

    KnobControl (APVTS& state, const juce::String& parameterID,
                 const juce::String& labelText, juce::Colour accent,
                 Size size = Size::medium);

    void resized() override;

    /** Height this control wants, including label and readout. */
    static int preferredHeight (Size size);
    static int preferredWidth (Size size);

    void setLabelText (const juce::String& text);

private:
    void updateValueText();

    juce::Slider slider;
    juce::Label nameLabel;
    juce::Label valueLabel;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
    Size knobSize;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobControl)
};

// ---------------------------------------------------------------------------

/** Horizontal row of mutually exclusive buttons bound to a choice parameter —
    the hardware idiom for a short list you want visible at all times. */
class ChoiceStrip final : public juce::Component
{
public:
    ChoiceStrip (APVTS& state, const juce::String& parameterID, juce::Colour accent,
                 const juce::StringArray& overrideLabels = {});

    void resized() override;

private:
    void showIndex (int index);

    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    juce::RangedAudioParameter* parameter = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoiceStrip)
};

// ---------------------------------------------------------------------------

/** Bare indicator LED bound to a bool parameter, used for module power and for
    the sequencer's step enables — a round pip for the former, a full-width bar
    for the latter, where it has to read as part of a column. */
class LedToggle final : public juce::Button
{
public:
    enum class Style { pip, bar };

    LedToggle (APVTS& state, const juce::String& parameterID, juce::Colour accent,
               Style style = Style::pip);

    void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;

private:
    juce::Colour accentColour;
    Style ledStyle;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LedToggle)
};

// ---------------------------------------------------------------------------

/** Labelled toggle with an LED, bound to a bool parameter. */
class ParamToggle final : public juce::Component
{
public:
    ParamToggle (APVTS& state, const juce::String& parameterID,
                 const juce::String& text, juce::Colour accent);

    void resized() override;

private:
    juce::ToggleButton button;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamToggle)
};

// ---------------------------------------------------------------------------

/** Dropdown bound to a choice parameter, for lists too long to lay out flat. */
class ChoiceCombo final : public juce::Component
{
public:
    ChoiceCombo (APVTS& state, const juce::String& parameterID, juce::Colour accent);

    void resized() override;
    juce::ComboBox& getBox() noexcept { return box; }

private:
    juce::ComboBox box;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChoiceCombo)
};

// ---------------------------------------------------------------------------

/** Framed module with a title bar, an accent colour and an optional power LED.
    Every panel in the plugin is one of these. */
class ModulePanel : public juce::Component
{
public:
    ModulePanel (const juce::String& title, juce::Colour accent);

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Adds the power LED in the title bar, bound to a bool parameter. */
    void addPowerLed (APVTS& state, const juce::String& parameterID);

    void setTitle (const juce::String& newTitle);

    juce::Rectangle<int> getContentBounds() const;
    juce::Colour getAccent() const noexcept { return accentColour; }

    static constexpr int headerHeight = 23;

protected:
    /** Called when the content area changes; override instead of resized(). */
    virtual void layoutContent (juce::Rectangle<int> area) = 0;

private:
    juce::String titleText;
    juce::Colour accentColour;
    std::unique_ptr<LedToggle> powerLed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModulePanel)
};

} // namespace vs::gui
