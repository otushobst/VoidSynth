#include "GUI/ModMatrixPanel.h"
#include "Parameters/ParamIDs.h"

namespace vs::gui
{

namespace
{
    constexpr int kRowHeight = 24;
    constexpr int kRowGap = 5;
    constexpr int kCaptionHeight = 13;
    constexpr int kIndexWidth = 24;
    constexpr int kArrowWidth = 16;
    constexpr int kAmountWidth = 118;
}

BarControl::BarControl (APVTS& state, const juce::String& parameterID,
                        juce::Colour accent, int textBoxWidth)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, textBoxWidth, 20);
    slider.setColour (juce::Slider::trackColourId, accent);
    addAndMakeVisible (slider);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, parameterID, slider);

    if (auto* parameter = state.getParameter (parameterID))
        slider.setTooltip (parameter->getName (64));
}

void BarControl::resized()
{
    slider.setBounds (getLocalBounds());
}

// ---------------------------------------------------------------------------

ModMatrixPanel::ModMatrixPanel (APVTS& state)
{
    const auto accent = juce::Colour (colours::modulation);

    rows.resize ((size_t) kNumModSlots);

    for (int i = 0; i < kNumModSlots; ++i)
    {
        auto& row = rows[(size_t) i];

        row.source = std::make_unique<ChoiceCombo> (state, pid::mod (i, pid::modParam::source), accent);
        row.dest   = std::make_unique<ChoiceCombo> (state, pid::mod (i, pid::modParam::dest), accent);
        row.amount = std::make_unique<BarControl>  (state, pid::mod (i, pid::modParam::amount), accent, 52);
        row.scale  = std::make_unique<ChoiceCombo> (state, pid::mod (i, pid::modParam::scale), accent);

        addAndMakeVisible (*row.source);
        addAndMakeVisible (*row.dest);
        addAndMakeVisible (*row.amount);
        addAndMakeVisible (*row.scale);
    }

    styleCaption (sourceCaption, 8.5f, juce::Justification::centredLeft);
    styleCaption (destCaption,   8.5f, juce::Justification::centredLeft);
    styleCaption (amountCaption, 8.5f, juce::Justification::centredLeft);
    styleCaption (scaleCaption,  8.5f, juce::Justification::centredLeft);

    sourceCaption.setText ("Source", juce::dontSendNotification);
    destCaption.setText ("Destination", juce::dontSendNotification);
    amountCaption.setText ("Amount", juce::dontSendNotification);
    scaleCaption.setText ("Scale × amount", juce::dontSendNotification);

    addAndMakeVisible (sourceCaption);
    addAndMakeVisible (destCaption);
    addAndMakeVisible (amountCaption);
    addAndMakeVisible (scaleCaption);
}

void ModMatrixPanel::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (colours::labelDim));
    g.setFont (fonts::mono (10.0f));

    auto area = getLocalBounds().withTrimmedTop (kCaptionHeight + 4);

    const int available = getWidth() - kIndexWidth - kArrowWidth - kAmountWidth;
    const int comboWidth = juce::jmax (60, available / 3);

    for (int i = 0; i < (int) rows.size(); ++i)
    {
        auto row = area.removeFromTop (kRowHeight);
        area.removeFromTop (kRowGap);

        g.drawText (juce::String (i + 1).paddedLeft ('0', 2),
                    row.removeFromLeft (kIndexWidth), juce::Justification::centred);

        row.removeFromLeft (comboWidth);
        g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92"),
                    row.removeFromLeft (kArrowWidth), juce::Justification::centred);
    }
}

void ModMatrixPanel::resized()
{
    auto area = getLocalBounds();

    // Captions line up over the columns they describe.
    auto captionRow = area.removeFromTop (kCaptionHeight);
    area.removeFromTop (4);

    const int available = captionRow.getWidth() - kIndexWidth - kArrowWidth - kAmountWidth;
    const int comboWidth = juce::jmax (60, available / 3);

    captionRow.removeFromLeft (kIndexWidth);
    sourceCaption.setBounds (captionRow.removeFromLeft (comboWidth));
    captionRow.removeFromLeft (kArrowWidth);
    destCaption.setBounds (captionRow.removeFromLeft (comboWidth));
    amountCaption.setBounds (captionRow.removeFromLeft (kAmountWidth));
    scaleCaption.setBounds (captionRow);

    for (auto& row : rows)
    {
        auto line = area.removeFromTop (kRowHeight);
        area.removeFromTop (kRowGap);

        line.removeFromLeft (kIndexWidth);
        row.source->setBounds (line.removeFromLeft (comboWidth).withTrimmedRight (4)
                                   .withSizeKeepingCentre (comboWidth - 4, 21));
        line.removeFromLeft (kArrowWidth);
        row.dest->setBounds (line.removeFromLeft (comboWidth).withTrimmedRight (4)
                                 .withSizeKeepingCentre (comboWidth - 4, 21));
        row.amount->setBounds (line.removeFromLeft (kAmountWidth).withTrimmedRight (6));
        row.scale->setBounds (line.withSizeKeepingCentre (line.getWidth(), 21));
    }
}

} // namespace vs::gui
