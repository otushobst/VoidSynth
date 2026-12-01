#include "GUI/VoidLookAndFeel.h"

namespace vs::gui
{

namespace fonts
{
    juce::Font label (float height)
    {
        auto font = juce::Font (juce::FontOptions (height, juce::Font::bold));
        font.setExtraKerningFactor (0.11f);
        return font;
    }

    juce::Font mono (float height)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                              height, juce::Font::plain));
    }

    juce::Font display (float height)
    {
        auto font = juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                                   height, juce::Font::bold));
        font.setExtraKerningFactor (0.22f);
        return font;
    }
}

namespace
{
    constexpr float kRotaryStart = juce::MathConstants<float>::pi * 1.2f;
    constexpr float kRotaryEnd   = juce::MathConstants<float>::pi * 2.8f;

    bool isBipolar (const juce::Slider& slider)
    {
        return slider.getMinimum() < -1.0e-6;
    }

    bool isLane (const juce::Slider& slider)
    {
        return (bool) slider.getProperties().getWithDefault ("lane", false);
    }

    juce::Colour accentOf (const juce::Slider& slider)
    {
        return slider.findColour (juce::Slider::rotarySliderFillColourId);
    }
}

VoidLookAndFeel::VoidLookAndFeel()
{
    using namespace juce;

    setColour (ResizableWindow::backgroundColourId, Colour (colours::panel));
    setColour (Slider::rotarySliderFillColourId,    Colour (colours::source));
    setColour (Slider::rotarySliderOutlineColourId, Colour (colours::track));
    setColour (Slider::textBoxTextColourId,         Colour (colours::text));
    setColour (Slider::textBoxOutlineColourId,      Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId,   Colours::transparentBlack);
    setColour (Slider::trackColourId,               Colour (colours::source));
    setColour (Slider::backgroundColourId,          Colour (colours::well));

    setColour (Label::textColourId,                 Colour (colours::label));

    setColour (ComboBox::backgroundColourId,        Colour (colours::well));
    setColour (ComboBox::textColourId,              Colour (colours::text));
    setColour (ComboBox::outlineColourId,           Colours::black);
    setColour (ComboBox::arrowColourId,             Colour (colours::labelDim));

    setColour (PopupMenu::backgroundColourId,       Colour (colours::raised));
    setColour (PopupMenu::textColourId,             Colour (colours::text));
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (colours::hairline));
    setColour (PopupMenu::highlightedTextColourId,  Colours::white);

    setColour (TextButton::buttonColourId,          Colour (colours::well));
    setColour (TextButton::buttonOnColourId,        Colour (colours::raised));
    setColour (TextButton::textColourOffId,         Colour (colours::labelDim));
    setColour (TextButton::textColourOnId,          Colour (colours::text));

    setColour (ToggleButton::textColourId,          Colour (colours::label));
    setColour (ToggleButton::tickColourId,          Colour (colours::source));

    setColour (TabbedComponent::backgroundColourId, Colour (colours::module));
    setColour (TabbedComponent::outlineColourId,    Colours::black);
    setColour (TabbedButtonBar::tabOutlineColourId, Colours::transparentBlack);
    setColour (TabbedButtonBar::frontOutlineColourId, Colours::transparentBlack);
    setColour (TabbedButtonBar::tabTextColourId,    Colour (colours::labelDim));
    setColour (TabbedButtonBar::frontTextColourId,  Colour (colours::text));

    setColour (TooltipWindow::backgroundColourId,   Colour (colours::raised));
    setColour (TooltipWindow::textColourId,         Colour (colours::text));
}

void VoidLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float, float, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const auto accent = accentOf (slider);
    const auto arcRadius = radius - 1.5f;
    const auto lineWidth = juce::jmax (2.0f, radius * 0.16f);

    const float angle = kRotaryStart + sliderPos * (kRotaryEnd - kRotaryStart);

    // --- track ---------------------------------------------------------
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                         kRotaryStart, kRotaryEnd, true);
    g.setColour (juce::Colour (colours::track));
    g.strokePath (track, juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    // --- value arc, from the centre when the range is bipolar ----------
    const float fromAngle = isBipolar (slider)
                              ? kRotaryStart + 0.5f * (kRotaryEnd - kRotaryStart)
                              : kRotaryStart;

    if (std::abs (angle - fromAngle) > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (lineWidth, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // --- body ----------------------------------------------------------
    const auto body = juce::Rectangle<float> (radius * 1.42f, radius * 1.42f).withCentre (centre);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a4a53), body.getTopLeft(),
                                             juce::Colour (0xff161e22), body.getBottomRight(), false));
    g.fillEllipse (body);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (body, 1.0f);

    // --- pointer -------------------------------------------------------
    const float pointerLength = body.getWidth() * 0.40f;
    const float pointerThickness = juce::jmax (1.6f, radius * 0.12f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-pointerThickness * 0.5f, -(body.getHeight() * 0.5f - 1.0f),
                                 pointerThickness, pointerLength, pointerThickness * 0.5f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle).translated (centre));

    g.setColour (accent);
    g.fillPath (pointer);
}

void VoidLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float, float,
                                        juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto accent = slider.findColour (juce::Slider::trackColourId);
    const bool vertical = style == juce::Slider::LinearVertical
                        || style == juce::Slider::LinearBarVertical;

    g.setColour (juce::Colour (colours::well));
    g.fillRoundedRectangle (bounds, 2.0f);

    if (vertical)
    {
        // Sequencer note lanes read from the middle out, matching the way a
        // pattern is actually edited: zero in the centre, up or down from there.
        if (isLane (slider))
        {
            g.setColour (juce::Colour (colours::track));
            g.fillRect (bounds.getX(), bounds.getCentreY() - 0.5f, bounds.getWidth(), 1.0f);
        }

        const float top = juce::jlimit (bounds.getY(), bounds.getBottom(), sliderPos);
        g.setColour (accent);
        g.fillRoundedRectangle (bounds.withTop (top).reduced (1.0f, 0.0f), 2.0f);
    }
    else if (isBipolar (slider))
    {
        // Bipolar bars fill out from the centre, so the sign of the value is
        // visible at a glance instead of having to be read.
        const float centre = bounds.getCentreX();
        const float position = juce::jlimit (bounds.getX(), bounds.getRight(), sliderPos);

        g.setColour (juce::Colour (colours::track));
        g.fillRect (centre - 0.5f, bounds.getY(), 1.0f, bounds.getHeight());

        if (std::abs (position - centre) > 0.5f)
        {
            g.setColour (accent);
            g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (centre, position),
                                                            bounds.getY() + 1.0f,
                                                            std::abs (position - centre),
                                                            bounds.getHeight() - 2.0f), 2.0f);
        }
    }
    else
    {
        const float right = juce::jlimit (bounds.getX(), bounds.getRight(), sliderPos);
        g.setColour (accent);
        g.fillRoundedRectangle (bounds.withRight (right).reduced (0.0f, 1.0f), 2.0f);
    }

    g.setColour (juce::Colours::black.withAlpha (0.65f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 2.0f, 1.0f);
}

juce::Label* VoidLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setFont (fonts::mono (10.5f));
    label->setJustificationType (juce::Justification::centred);
    label->setColour (juce::Label::outlineWhenEditingColourId, juce::Colour (colours::source));
    return label;
}

void VoidLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                    int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);

    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) width - 11.0f;
    const float cy = (float) height * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);

    g.setColour (box.findColour (juce::ComboBox::arrowColourId)
                    .withAlpha (box.isEnabled() ? 1.0f : 0.3f));
    g.fillPath (arrow);
}

juce::Font VoidLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return fonts::mono (11.0f);
}

void VoidLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (7, 1, box.getWidth() - 22, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

void VoidLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (juce::Colour (colours::raised));
    g.setColour (juce::Colours::black);
    g.drawRect (0, 0, width, height, 1);
}

juce::Font VoidLookAndFeel::getPopupMenuFont()
{
    return fonts::mono (12.0f);
}

void VoidLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                            const juce::Colour&,
                                            bool shouldDrawButtonAsHighlighted,
                                            bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool on = button.getToggleState();

    if (on)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b383f), bounds.getTopLeft(),
                                                 juce::Colour (0xff1f292e), bounds.getBottomLeft(), false));
    }
    else
    {
        g.setColour (juce::Colour (colours::well).brighter (shouldDrawButtonAsDown ? 0.12f
                                                          : shouldDrawButtonAsHighlighted ? 0.06f
                                                                                          : 0.0f));
    }

    g.fillRoundedRectangle (bounds, 3.0f);

    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    if (on)
    {
        // A lit pip on the left is how hardware tells you which option is live.
        const auto pip = juce::Rectangle<float> (4.0f, 4.0f)
                           .withCentre ({ bounds.getX() + 7.0f, bounds.getCentreY() });
        g.setColour (button.findColour (juce::TextButton::textColourOnId));
        g.fillEllipse (pip);
    }
}

juce::Font VoidLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return fonts::label (juce::jlimit (8.0f, 11.0f, (float) buttonHeight * 0.44f));
}

void VoidLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                      bool shouldDrawButtonAsHighlighted, bool)
{
    const bool on = button.getToggleState();

    auto colour = on ? button.findColour (juce::TextButton::textColourOnId)
                     : button.findColour (juce::TextButton::textColourOffId);

    if (! on && shouldDrawButtonAsHighlighted)
        colour = colour.brighter (0.4f);

    g.setColour (colour);
    g.setFont (getTextButtonFont (button, button.getHeight()));

    auto area = button.getLocalBounds();
    if (on)
        area.removeFromLeft (10);

    g.drawFittedText (button.getButtonText().toUpperCase(), area,
                      juce::Justification::centred, 1, 0.8f);
}

void VoidLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                        bool shouldDrawButtonAsHighlighted, bool)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool on = button.getToggleState();
    const auto accent = button.findColour (juce::ToggleButton::tickColourId);

    g.setColour (juce::Colour (on ? colours::raised : colours::well)
                    .brighter (shouldDrawButtonAsHighlighted ? 0.06f : 0.0f));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);

    const auto led = juce::Rectangle<float> (5.0f, 5.0f)
                       .withCentre ({ bounds.getX() + 9.0f, bounds.getCentreY() });

    if (on)
    {
        g.setColour (accent.withAlpha (0.35f));
        g.fillEllipse (led.expanded (2.5f));
    }

    g.setColour (on ? accent : juce::Colour (colours::ledOff));
    g.fillEllipse (led);

    g.setColour (juce::Colour (on ? colours::text : colours::labelDim));
    g.setFont (fonts::label (juce::jlimit (8.0f, 10.5f, bounds.getHeight() * 0.42f)));
    g.drawFittedText (button.getButtonText().toUpperCase(),
                      button.getLocalBounds().withTrimmedLeft (17).withTrimmedRight (4),
                      juce::Justification::centredLeft, 1, 0.8f);
}

} // namespace vs::gui
