#include "GUI/ModulationPanel.h"
#include "Parameters/ParamIDs.h"

namespace vs::gui
{

namespace
{
    const juce::StringArray kLfoWaveLabels { "Sin", "Tri", "Up", "Dn", "Sqr", "Rnd", "Smt" };

    /** Logarithmic 0..1 position of a time value, matching the knob taper. */
    float timeProportion (float milliseconds, float maximum)
    {
        return std::log (1.0f + juce::jmax (0.0f, milliseconds))
                 / std::log (1.0f + maximum);
    }
}

EnvelopeDisplay::EnvelopeDisplay (APVTS& state,
                                 const juce::String& attackID, const juce::String& decayID,
                                 const juce::String& sustainID, const juce::String& releaseID,
                                 juce::Colour accent)
    : accentColour (accent)
{
    const auto attach = [this, &state] (const juce::String& id, float* target)
    {
        if (auto* parameter = state.getParameter (id))
        {
            auto attachment = std::make_unique<juce::ParameterAttachment> (
                *parameter,
                [this, target] (float value) { *target = value; repaint(); });

            attachment->sendInitialUpdate();
            attachments.push_back (std::move (attachment));
        }
    };

    attach (attackID, &attackMs);
    attach (decayID, &decayMs);
    attach (sustainID, &sustain);
    attach (releaseID, &releaseMs);
}

void EnvelopeDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (colours::well));
    g.fillRoundedRectangle (bounds, 3.0f);

    const auto plot = bounds.reduced (3.0f, 4.0f);

    const float attackWidth  = plot.getWidth() * 0.26f * timeProportion (attackMs, 10000.0f);
    const float decayWidth   = plot.getWidth() * 0.26f * timeProportion (decayMs, 20000.0f);
    const float releaseWidth = plot.getWidth() * 0.26f * timeProportion (releaseMs, 20000.0f);

    const float sustainY = juce::jmap (juce::jlimit (0.0f, 1.0f, sustain),
                                       plot.getBottom(), plot.getY());

    const float x0 = plot.getX();
    const float x1 = x0 + attackWidth;
    const float x2 = x1 + decayWidth;
    const float x3 = juce::jmax (x2, plot.getRight() - releaseWidth);
    const float x4 = plot.getRight();

    juce::Path trace;
    trace.startNewSubPath (x0, plot.getBottom());
    trace.lineTo (x1, plot.getY());
    trace.lineTo (x2, sustainY);
    trace.lineTo (x3, sustainY);
    trace.lineTo (x4, plot.getBottom());

    auto filled = trace;
    filled.closeSubPath();

    g.setColour (accentColour.withAlpha (0.13f));
    g.fillPath (filled);

    // sustain segment marker: the one part that is held, not travelled
    g.setColour (juce::Colour (colours::track));
    g.fillRect (x2, sustainY - 0.5f, x3 - x2, 1.0f);

    g.setColour (accentColour);
    g.strokePath (trace, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);
}

// ---------------------------------------------------------------------------

EnvelopePanel::EnvelopePanel (APVTS& state, const juce::String& title,
                              const juce::String& attackID, const juce::String& decayID,
                              const juce::String& sustainID, const juce::String& releaseID)
    : ModulePanel (title, juce::Colour (colours::modulation)),
      display (state, attackID, decayID, sustainID, releaseID, getAccent()),
      attackKnob  (state, attackID,  "A", getAccent(), KnobControl::Size::small),
      decayKnob   (state, decayID,   "D", getAccent(), KnobControl::Size::small),
      sustainKnob (state, sustainID, "S", getAccent(), KnobControl::Size::small),
      releaseKnob (state, releaseID, "R", getAccent(), KnobControl::Size::small)
{
    addAndMakeVisible (display);
    addAndMakeVisible (attackKnob);
    addAndMakeVisible (decayKnob);
    addAndMakeVisible (sustainKnob);
    addAndMakeVisible (releaseKnob);
}

void EnvelopePanel::layoutContent (juce::Rectangle<int> area)
{
    display.setBounds (area.removeFromTop (juce::jmax (34, area.getHeight() - 64)));
    area.removeFromTop (6);

    auto row = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::small));
    const float width = (float) row.getWidth() / 4.0f;
    juce::Component* knobs[] = { &attackKnob, &decayKnob, &sustainKnob, &releaseKnob };

    for (int i = 0; i < 4; ++i)
    {
        const int x = juce::roundToInt ((float) i * width);
        const int right = juce::roundToInt ((float) (i + 1) * width);
        knobs[i]->setBounds (row.getX() + x, row.getY(), right - x - 2, row.getHeight());
    }
}

// ---------------------------------------------------------------------------

LfoPanel::LfoPanel (APVTS& state, int lfoIndex)
    : ModulePanel (lfoIndex == 0 ? "LFO 1  ·  per voice" : "LFO 2  ·  global",
                   juce::Colour (colours::modulation)),
      perVoice (lfoIndex == 0),
      waveStrip (state, lfoIndex == 0 ? pid::lfo1Wave : pid::lfo2Wave,
                 getAccent(), kLfoWaveLabels),
      rateKnob (state, lfoIndex == 0 ? pid::lfo1Rate : pid::lfo2Rate, "Rate",
                getAccent(), KnobControl::Size::large),
      syncToggle (state, lfoIndex == 0 ? pid::lfo1Sync : pid::lfo2Sync, "Sync", getAccent()),
      divisionBox (state, lfoIndex == 0 ? pid::lfo1Div : pid::lfo2Div, getAccent())
{
    addAndMakeVisible (waveStrip);
    addAndMakeVisible (rateKnob);
    addAndMakeVisible (syncToggle);
    addAndMakeVisible (divisionBox);

    styleCaption (divisionCaption, 8.5f, juce::Justification::centredLeft);
    divisionCaption.setText ("Division", juce::dontSendNotification);
    addAndMakeVisible (divisionCaption);

    if (perVoice)
    {
        delayKnob = std::make_unique<KnobControl> (state, pid::lfo1Delay, "Delay", getAccent());
        addAndMakeVisible (*delayKnob);

        keySyncToggle = std::make_unique<ParamToggle> (state, pid::lfo1KeySync, "Key Sync", getAccent());
        addAndMakeVisible (*keySyncToggle);
    }
}

void LfoPanel::layoutContent (juce::Rectangle<int> area)
{
    waveStrip.setBounds (area.removeFromTop (21));
    area.removeFromTop (8);

    auto row = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::large));

    rateKnob.setBounds (row.removeFromLeft (juce::jmin (78, row.getWidth() / 3)));

    if (delayKnob != nullptr)
    {
        row.removeFromLeft (4);
        delayKnob->setBounds (row.removeFromLeft (juce::jmin (70, row.getWidth() / 2)));
    }

    row.removeFromLeft (8);

    auto column = row.withTrimmedTop (2);
    syncToggle.setBounds (column.removeFromTop (22));
    column.removeFromTop (5);
    divisionCaption.setBounds (column.removeFromTop (11));
    divisionBox.setBounds (column.removeFromTop (21));

    if (keySyncToggle != nullptr)
    {
        column.removeFromTop (5);
        keySyncToggle->setBounds (column.removeFromTop (22));
    }
}

} // namespace vs::gui
