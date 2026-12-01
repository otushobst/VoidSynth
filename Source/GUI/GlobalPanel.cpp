#include "GUI/GlobalPanel.h"
#include "Parameters/ParamIDs.h"

namespace vs::gui
{

namespace
{
    const juce::StringArray kGlideLabels { "Off", "Legato", "Always" };
    const juce::StringArray kRoutingLabels { "Serial", "Parallel" };
}

VoicePanel::VoicePanel (APVTS& state)
    : ModulePanel ("Voice", juce::Colour (colours::source)),
      polyKnob  (state, pid::polyphony, "Poly",  getAccent(), KnobControl::Size::small),
      glideKnob (state, pid::glideTime, "Glide", getAccent(), KnobControl::Size::small),
      bendKnob  (state, pid::bendRange, "Bend",  getAccent(), KnobControl::Size::small),
      glideStrip (state, pid::glideMode, getAccent(), kGlideLabels),
      velocityKnob (state, pid::velSensAmp, "Vel > Amp", getAccent()),
      masterKnob   (state, pid::masterVolume, "Master", getAccent(), KnobControl::Size::large)
{
    addAndMakeVisible (polyKnob);
    addAndMakeVisible (glideKnob);
    addAndMakeVisible (bendKnob);
    addAndMakeVisible (glideStrip);
    addAndMakeVisible (velocityKnob);
    addAndMakeVisible (masterKnob);

    styleCaption (glideCaption, 8.5f, juce::Justification::centredLeft);
    glideCaption.setText ("Glide mode", juce::dontSendNotification);
    addAndMakeVisible (glideCaption);
}

void VoicePanel::layoutContent (juce::Rectangle<int> area)
{
    auto topRow = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::small));
    {
        juce::Component* knobs[] = { &polyKnob, &glideKnob, &bendKnob };
        const float width = (float) topRow.getWidth() / 3.0f;

        for (int i = 0; i < 3; ++i)
        {
            const int x = juce::roundToInt ((float) i * width);
            const int right = juce::roundToInt ((float) (i + 1) * width);
            knobs[i]->setBounds (topRow.getX() + x, topRow.getY(), right - x - 2, topRow.getHeight());
        }
    }

    area.removeFromTop (6);
    glideCaption.setBounds (area.removeFromTop (12));
    area.removeFromTop (2);
    glideStrip.setBounds (area.removeFromTop (21));
    area.removeFromTop (8);

    auto bottomRow = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::large));
    masterKnob.setBounds (bottomRow.removeFromLeft (juce::jmin (84, bottomRow.getWidth() / 2)));
    bottomRow.removeFromLeft (6);
    velocityKnob.setBounds (bottomRow.removeFromLeft (juce::jmin (76, bottomRow.getWidth())));
}

// ---------------------------------------------------------------------------

RoutingPanel::RoutingPanel (APVTS& state)
    : ModulePanel ("Routing  ·  Shaper", juce::Colour (colours::shaping)),
      routingStrip (state, pid::filterRouting, getAccent(), kRoutingLabels),
      balanceKnob (state, pid::filterBalance, "Flt Balance", getAccent()),
      shaperDriveKnob (state, pid::shaperDrive, "Shaper Drive", getAccent()),
      shaperToggle (state, pid::shaperOn, "Shaper", getAccent())
{
    addAndMakeVisible (routingStrip);
    addAndMakeVisible (balanceKnob);
    addAndMakeVisible (shaperDriveKnob);
    addAndMakeVisible (shaperToggle);

    styleCaption (explanation, 8.5f, juce::Justification::centredLeft);
    explanation.setText ("Serial: F1 \xe2\x86\x92 F2   \xc2\xb7   Parallel: balance mixes F1 / F2",
                         juce::dontSendNotification);
    addAndMakeVisible (explanation);
}

void RoutingPanel::layoutContent (juce::Rectangle<int> area)
{
    routingStrip.setBounds (area.removeFromTop (21));
    area.removeFromTop (8);

    auto row = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::medium));
    balanceKnob.setBounds (row.removeFromLeft (juce::jmin (78, row.getWidth() / 3)));
    shaperDriveKnob.setBounds (row.removeFromLeft (juce::jmin (84, row.getWidth() / 2)));

    row.removeFromLeft (6);
    shaperToggle.setBounds (row.withSizeKeepingCentre (juce::jmin (84, row.getWidth()), 22));

    area.removeFromTop (6);
    explanation.setBounds (area.removeFromTop (juce::jmin (14, area.getHeight())));
}

} // namespace vs::gui
