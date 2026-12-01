#include "GUI/OscillatorPanel.h"
#include "Parameters/ParamIDs.h"

namespace vs::gui
{

namespace
{
    const juce::StringArray kTypeLabels { "Analog", "Multi", "FM", "Noise" };
    const juce::StringArray kWaveLabels { "Sin", "Tri", "Saw", "Sqr", "Pls" };

    /** Shape / mod labels per oscillator type, in OscType order. */
    struct TypeLabels { const char* shape; const char* mod; };

    constexpr TypeLabels kLabelsForType[] =
    {
        { "Pulse W", "Sub" },      // analog
        { "Detune",  "Mix" },      // multi osc
        { "Ratio",   "FM Amt" },   // fm pair
        { "Colour",  "Density" }   // noise
    };
}

OscillatorPanel::OscillatorPanel (APVTS& state, int slotIndex)
    : ModulePanel ("Osc " + juce::String (slotIndex + 1), juce::Colour (colours::source)),
      typeStrip (state, pid::osc (slotIndex, pid::oscParam::type), getAccent(), kTypeLabels),
      waveStrip (state, pid::osc (slotIndex, pid::oscParam::wave), getAccent(), kWaveLabels),
      octaveKnob (state, pid::osc (slotIndex, pid::oscParam::octave), "Oct", getAccent(), KnobControl::Size::small),
      semiKnob   (state, pid::osc (slotIndex, pid::oscParam::semi),   "Semi", getAccent(), KnobControl::Size::small),
      fineKnob   (state, pid::osc (slotIndex, pid::oscParam::fine),   "Fine", getAccent(), KnobControl::Size::small),
      shapeKnob  (state, pid::osc (slotIndex, pid::oscParam::shape),  "Shape", getAccent()),
      modKnob    (state, pid::osc (slotIndex, pid::oscParam::modAmt), "Mod", getAccent()),
      levelKnob  (state, pid::osc (slotIndex, pid::oscParam::level),  "Level", getAccent()),
      panKnob    (state, pid::osc (slotIndex, pid::oscParam::pan),    "Pan", getAccent(), KnobControl::Size::small),
      syncKnob   (state, pid::osc (slotIndex, pid::oscParam::syncAmount), "Sync", getAccent(), KnobControl::Size::small),
      keyTrackToggle (state, pid::osc (slotIndex, pid::oscParam::keyTrack), "Kbd", getAccent())
{
    addPowerLed (state, pid::osc (slotIndex, pid::oscParam::on));

    addAndMakeVisible (typeStrip);
    addAndMakeVisible (waveStrip);
    addAndMakeVisible (octaveKnob);
    addAndMakeVisible (semiKnob);
    addAndMakeVisible (fineKnob);
    addAndMakeVisible (shapeKnob);
    addAndMakeVisible (modKnob);
    addAndMakeVisible (levelKnob);
    addAndMakeVisible (panKnob);
    addAndMakeVisible (syncKnob);
    addAndMakeVisible (keyTrackToggle);

    if (auto* typeParameter = state.getParameter (pid::osc (slotIndex, pid::oscParam::type)))
    {
        typeAttachment = std::make_unique<juce::ParameterAttachment> (
            *typeParameter,
            [this] (float value) { applyType (juce::roundToInt (value)); });

        typeAttachment->sendInitialUpdate();
    }
}

void OscillatorPanel::applyType (int typeIndex)
{
    const int index = juce::jlimit (0, (int) OscType::numTypes - 1, typeIndex);

    shapeKnob.setLabelText (kLabelsForType[index].shape);
    modKnob.setLabelText (kLabelsForType[index].mod);

    // Noise has no waveform to pick and only the Analog slot can hard sync, so
    // those controls go away rather than sitting there doing nothing.
    waveStrip.setVisible ((OscType) index != OscType::noise);
    syncKnob.setVisible ((OscType) index == OscType::analog);
}

void OscillatorPanel::layoutContent (juce::Rectangle<int> area)
{
    const auto layoutRow = [] (juce::Rectangle<int> row, std::initializer_list<juce::Component*> items)
    {
        const int count = (int) items.size();
        if (count == 0)
            return;

        const float width = (float) row.getWidth() / (float) count;
        int i = 0;

        for (auto* item : items)
        {
            const int x = juce::roundToInt ((float) i * width);
            const int right = juce::roundToInt ((float) (i + 1) * width);
            item->setBounds (row.getX() + x, row.getY(), right - x - 2, row.getHeight());
            ++i;
        }
    };

    typeStrip.setBounds (area.removeFromTop (21));
    area.removeFromTop (5);

    waveStrip.setBounds (area.removeFromTop (21));
    area.removeFromTop (6);

    layoutRow (area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::small)),
               { &octaveKnob, &semiKnob, &fineKnob });
    area.removeFromTop (4);

    layoutRow (area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::medium)),
               { &shapeKnob, &modKnob, &levelKnob });
    area.removeFromTop (4);

    auto bottom = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::small));
    const int third = bottom.getWidth() / 3;

    panKnob.setBounds (bottom.removeFromLeft (third).withTrimmedRight (2));
    syncKnob.setBounds (bottom.removeFromLeft (third).withTrimmedRight (2));

    const int toggleWidth = juce::jmin (74, bottom.getWidth());
    keyTrackToggle.setBounds (bottom.withSizeKeepingCentre (toggleWidth, 22));
}

} // namespace vs::gui
