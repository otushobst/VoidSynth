#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace vs::gui
{

/** Panel palette.

    Three accent hues encode signal flow — sources, shaping, modulation — plus
    a fourth for the sequencer. Every module picks one, and nothing else in the
    panel is allowed to be colourful, so the colour always means something. */
namespace colours
{
    inline constexpr juce::uint32 panel     = 0xff0f1417;
    inline constexpr juce::uint32 module    = 0xff151c20;
    inline constexpr juce::uint32 moduleLow = 0xff111719;
    inline constexpr juce::uint32 well      = 0xff090d0f;
    inline constexpr juce::uint32 raised    = 0xff1f292e;
    inline constexpr juce::uint32 hairline  = 0xff324149;
    inline constexpr juce::uint32 track     = 0xff232e34;
    inline constexpr juce::uint32 labelDim  = 0xff6d7f87;
    inline constexpr juce::uint32 label     = 0xffa7b7bd;
    inline constexpr juce::uint32 text      = 0xffdae4e7;
    inline constexpr juce::uint32 ledOff    = 0xff2b373d;

    inline constexpr juce::uint32 source    = 0xff3ae0c6;
    inline constexpr juce::uint32 shaping   = 0xffff8c42;
    inline constexpr juce::uint32 modulation = 0xffa98cff;
    inline constexpr juce::uint32 sequencer = 0xffffd166;
}

/** Fonts: a letter-spaced sans for silkscreen labels, monospace for anything
    numeric so columns of values line up. */
namespace fonts
{
    juce::Font label (float height);
    juce::Font mono (float height);
    juce::Font display (float height);
}

class VoidLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    VoidLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;

    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    juce::Font getPopupMenuFont() override;

    void drawButtonBackground (juce::Graphics&, juce::Button&,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&,
                         bool shouldDrawButtonAsHighlighted,
                         bool shouldDrawButtonAsDown) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted,
                           bool shouldDrawButtonAsDown) override;
};

} // namespace vs::gui
