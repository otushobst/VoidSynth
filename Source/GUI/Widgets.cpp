#include "GUI/Widgets.h"

namespace vs::gui
{

void styleCaption (juce::Label& label, float height,
                   juce::Justification justification, juce::Colour colour)
{
    label.setFont (fonts::label (height));
    label.setJustificationType (justification);
    label.setColour (juce::Label::textColourId, colour);
    label.setInterceptsMouseClicks (false, false);
    label.setMinimumHorizontalScale (0.7f);
}

// ---------------------------------------------------------------------------
// KnobControl
// ---------------------------------------------------------------------------

namespace
{
    int knobDiameter (KnobControl::Size size)
    {
        switch (size)
        {
            case KnobControl::Size::small:  return 32;
            case KnobControl::Size::large:  return 52;
            case KnobControl::Size::medium:
            default:                        return 40;
        }
    }

    constexpr int kKnobLabelHeight = 11;
    constexpr int kKnobValueHeight = 12;
}

int KnobControl::preferredHeight (Size size)
{
    return knobDiameter (size) + kKnobLabelHeight + kKnobValueHeight + 2;
}

int KnobControl::preferredWidth (Size size)
{
    return juce::jmax (44, knobDiameter (size) + 8);
}

KnobControl::KnobControl (APVTS& state, const juce::String& parameterID,
                          const juce::String& labelText, juce::Colour accent, Size size)
    : knobSize (size)
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setVelocityBasedMode (false);
    slider.setMouseDragSensitivity (180);
    addAndMakeVisible (slider);

    styleCaption (nameLabel, 9.0f);
    nameLabel.setText (labelText, juce::dontSendNotification);
    addAndMakeVisible (nameLabel);

    valueLabel.setFont (fonts::mono (10.0f));
    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setColour (juce::Label::textColourId, juce::Colour (colours::text));
    valueLabel.setInterceptsMouseClicks (false, false);
    valueLabel.setMinimumHorizontalScale (0.6f);
    addAndMakeVisible (valueLabel);

    slider.onValueChange = [this] { updateValueText(); };

    attachment = std::make_unique<APVTS::SliderAttachment> (state, parameterID, slider);
    updateValueText();

    if (auto* parameter = state.getParameter (parameterID))
        slider.setTooltip (parameter->getName (64));
}

void KnobControl::setLabelText (const juce::String& text)
{
    nameLabel.setText (text, juce::dontSendNotification);
}

void KnobControl::updateValueText()
{
    valueLabel.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification);
}

void KnobControl::resized()
{
    auto area = getLocalBounds();

    valueLabel.setBounds (area.removeFromBottom (kKnobValueHeight));
    nameLabel.setBounds (area.removeFromBottom (kKnobLabelHeight));

    const int diameter = juce::jmin (area.getWidth(), area.getHeight(), knobDiameter (knobSize));
    slider.setBounds (area.withSizeKeepingCentre (diameter, diameter));
}

// ---------------------------------------------------------------------------
// ChoiceStrip
// ---------------------------------------------------------------------------

ChoiceStrip::ChoiceStrip (APVTS& state, const juce::String& parameterID, juce::Colour accent,
                          const juce::StringArray& overrideLabels)
{
    parameter = state.getParameter (parameterID);
    jassert (parameter != nullptr);

    if (parameter == nullptr)
        return;

    auto labels = overrideLabels.isEmpty() ? parameter->getAllValueStrings() : overrideLabels;

    for (int i = 0; i < labels.size(); ++i)
    {
        auto* button = buttons.add (new juce::TextButton (labels[i]));
        button->setClickingTogglesState (false);
        button->setColour (juce::TextButton::textColourOnId, accent);
        button->onClick = [this, i]
        {
            if (attachment != nullptr)
                attachment->setValueAsCompleteGesture ((float) i);
        };
        addAndMakeVisible (button);
    }

    attachment = std::make_unique<juce::ParameterAttachment> (
        *parameter,
        [this] (float newValue) { showIndex (juce::roundToInt (newValue)); });

    attachment->sendInitialUpdate();
}

void ChoiceStrip::showIndex (int index)
{
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == index, juce::dontSendNotification);
}

void ChoiceStrip::resized()
{
    if (buttons.isEmpty())
        return;

    auto area = getLocalBounds();
    const int count = buttons.size();
    const float width = (float) area.getWidth() / (float) count;

    for (int i = 0; i < count; ++i)
    {
        const int x = juce::roundToInt ((float) i * width);
        const int right = juce::roundToInt ((float) (i + 1) * width);
        buttons[i]->setBounds (area.getX() + x, area.getY(), right - x - 1, area.getHeight());
    }
}

// ---------------------------------------------------------------------------
// LedToggle
// ---------------------------------------------------------------------------

LedToggle::LedToggle (APVTS& state, const juce::String& parameterID, juce::Colour accent,
                      Style style)
    : juce::Button ({}), accentColour (accent), ledStyle (style)
{
    setClickingTogglesState (true);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, parameterID, *this);

    if (auto* parameter = state.getParameter (parameterID))
        setTooltip (parameter->getName (64));
}

void LedToggle::paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool)
{
    const bool on = getToggleState();
    const auto lit = on ? accentColour
                        : juce::Colour (colours::ledOff)
                              .brighter (shouldDrawButtonAsHighlighted ? 0.2f : 0.0f);

    if (ledStyle == Style::bar)
    {
        const auto bar = getLocalBounds().toFloat().reduced (0.0f, 0.5f);

        if (on)
        {
            g.setColour (accentColour.withAlpha (0.28f));
            g.fillRoundedRectangle (bar.expanded (1.5f), 3.0f);
        }

        g.setColour (lit);
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (bar.reduced (0.5f), 2.0f, 1.0f);
        return;
    }

    const auto led = getLocalBounds().toFloat().withSizeKeepingCentre (9.0f, 9.0f);

    if (on)
    {
        g.setColour (accentColour.withAlpha (0.3f));
        g.fillEllipse (led.expanded (3.0f));
    }

    g.setColour (lit);
    g.fillEllipse (led);

    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawEllipse (led, 1.0f);
}

// ---------------------------------------------------------------------------
// ParamToggle
// ---------------------------------------------------------------------------

ParamToggle::ParamToggle (APVTS& state, const juce::String& parameterID,
                          const juce::String& text, juce::Colour accent)
{
    button.setButtonText (text);
    button.setColour (juce::ToggleButton::tickColourId, accent);
    addAndMakeVisible (button);

    attachment = std::make_unique<APVTS::ButtonAttachment> (state, parameterID, button);

    if (auto* parameter = state.getParameter (parameterID))
        button.setTooltip (parameter->getName (64));
}

void ParamToggle::resized()
{
    button.setBounds (getLocalBounds());
}

// ---------------------------------------------------------------------------
// ChoiceCombo
// ---------------------------------------------------------------------------

ChoiceCombo::ChoiceCombo (APVTS& state, const juce::String& parameterID, juce::Colour accent)
{
    if (auto* parameter = state.getParameter (parameterID))
    {
        const auto items = parameter->getAllValueStrings();
        for (int i = 0; i < items.size(); ++i)
            box.addItem (items[i], i + 1);

        box.setTooltip (parameter->getName (64));
    }

    box.setColour (juce::ComboBox::arrowColourId, accent);
    addAndMakeVisible (box);

    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, parameterID, box);
}

void ChoiceCombo::resized()
{
    box.setBounds (getLocalBounds());
}

// ---------------------------------------------------------------------------
// ModulePanel
// ---------------------------------------------------------------------------

ModulePanel::ModulePanel (const juce::String& title, juce::Colour accent)
    : titleText (title.toUpperCase()), accentColour (accent)
{
}

void ModulePanel::setTitle (const juce::String& newTitle)
{
    titleText = newTitle.toUpperCase();
    repaint();
}

void ModulePanel::addPowerLed (APVTS& state, const juce::String& parameterID)
{
    powerLed = std::make_unique<LedToggle> (state, parameterID, accentColour);
    addAndMakeVisible (*powerLed);
    resized();
}

juce::Rectangle<int> ModulePanel::getContentBounds() const
{
    return getLocalBounds().withTrimmedTop (headerHeight).reduced (9, 0)
                           .withTrimmedBottom (9).withTrimmedTop (2);
}

void ModulePanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (juce::Colour (colours::module), bounds.getTopLeft(),
                                             juce::Colour (colours::moduleLow), bounds.getBottomLeft(),
                                             false));
    g.fillRoundedRectangle (bounds, 5.0f);

    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);

    // top bevel
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawLine (bounds.getX() + 3.0f, bounds.getY() + 1.0f,
                bounds.getRight() - 3.0f, bounds.getY() + 1.0f);

    auto header = getLocalBounds().removeFromTop (headerHeight);
    const int ledSpace = powerLed != nullptr ? 19 : 0;

    g.setColour (juce::Colour (colours::label));
    g.setFont (fonts::label (9.5f));
    const auto titleArea = header.withTrimmedLeft (9 + ledSpace).withTrimmedRight (9);
    g.drawFittedText (titleText, titleArea, juce::Justification::centredLeft, 1, 0.75f);

    // Accent rail trailing off to the right of the title. The title width is
    // estimated rather than measured: close enough for a decorative rule, and
    // it keeps text metrics out of the paint path.
    const float titleWidth = (float) titleText.length() * 7.0f;
    const float railStart = (float) titleArea.getX() + juce::jmin (titleWidth + 9.0f,
                                                                   (float) titleArea.getWidth());
    const float railEnd = (float) header.getRight() - 9.0f;

    if (railEnd > railStart + 4.0f)
    {
        g.setGradientFill (juce::ColourGradient (accentColour.withAlpha (0.45f), railStart, 0.0f,
                                                 accentColour.withAlpha (0.0f), railEnd, 0.0f, false));
        g.fillRect (juce::Rectangle<float> (railStart, (float) header.getCentreY(),
                                            railEnd - railStart, 1.0f));
    }

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawLine (bounds.getX() + 1.0f, (float) headerHeight,
                bounds.getRight() - 1.0f, (float) headerHeight);
}

void ModulePanel::resized()
{
    if (powerLed != nullptr)
        powerLed->setBounds (7, (headerHeight - 14) / 2, 16, 14);

    layoutContent (getContentBounds());
}

} // namespace vs::gui
