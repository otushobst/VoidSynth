#include "GUI/SequencerPanel.h"
#include "Parameters/ParamIDs.h"

namespace vs::gui
{

namespace
{
    const juce::StringArray kModeLabels { "Off", "Run", "Key Trig", "Step" };
    const juce::StringArray kDirectionLabels { "Fwd", "Rev", "Pend", "Rnd" };

    constexpr int kLaneHeight = 52;
    constexpr int kMiniLaneHeight = 9;
    constexpr int kColumnMinWidth = 46;

    void styleMiniLane (juce::Slider& slider, juce::Colour accent)
    {
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setColour (juce::Slider::trackColourId, accent);
    }
}

StepColumn::StepColumn (APVTS& state, int index)
    : stepIndex (index)
{
    const auto seqColour = juce::Colour (colours::sequencer);

    styleCaption (numberLabel, 9.0f);
    numberLabel.setFont (fonts::mono (9.5f));
    numberLabel.setText (juce::String (index + 1).paddedLeft ('0', 2), juce::dontSendNotification);
    addAndMakeVisible (numberLabel);

    noteSlider.setSliderStyle (juce::Slider::LinearVertical);
    noteSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    noteSlider.setColour (juce::Slider::trackColourId, seqColour);
    noteSlider.getProperties().set ("lane", true);
    noteSlider.onValueChange = [this]
    {
        noteLabel.setText (noteSlider.getTextFromValue (noteSlider.getValue()),
                           juce::dontSendNotification);
    };
    addAndMakeVisible (noteSlider);

    noteLabel.setFont (fonts::mono (10.0f));
    noteLabel.setJustificationType (juce::Justification::centred);
    noteLabel.setColour (juce::Label::textColourId, juce::Colour (colours::text));
    noteLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (noteLabel);

    styleMiniLane (velocitySlider, juce::Colour (colours::label));
    styleMiniLane (gateSlider,     juce::Colour (colours::shaping));
    styleMiniLane (curveSlider,    juce::Colour (colours::modulation));

    addAndMakeVisible (velocitySlider);
    addAndMakeVisible (gateSlider);
    addAndMakeVisible (curveSlider);

    noteAttachment     = std::make_unique<APVTS::SliderAttachment> (
                             state, pid::step (index, pid::stepParam::note), noteSlider);
    velocityAttachment = std::make_unique<APVTS::SliderAttachment> (
                             state, pid::step (index, pid::stepParam::vel), velocitySlider);
    gateAttachment     = std::make_unique<APVTS::SliderAttachment> (
                             state, pid::step (index, pid::stepParam::gate), gateSlider);
    curveAttachment    = std::make_unique<APVTS::SliderAttachment> (
                             state, pid::step (index, pid::stepParam::curve), curveSlider);

    noteLabel.setText (noteSlider.getTextFromValue (noteSlider.getValue()), juce::dontSendNotification);

    velocitySlider.setTooltip ("Step " + juce::String (index + 1) + " velocity");
    gateSlider.setTooltip ("Step " + juce::String (index + 1) + " gate length");
    curveSlider.setTooltip ("Step " + juce::String (index + 1) + " curve (mod source)");

    enableLed = std::make_unique<LedToggle> (state, pid::step (index, pid::stepParam::on),
                                             seqColour, LedToggle::Style::bar);
    addAndMakeVisible (*enableLed);
}

void StepColumn::setPlaying (bool shouldBePlaying)
{
    if (playing == shouldBePlaying)
        return;

    playing = shouldBePlaying;
    numberLabel.setColour (juce::Label::textColourId,
                           juce::Colour (playing ? colours::sequencer : colours::labelDim));
    repaint();
}

void StepColumn::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (playing ? 0xff17191a : colours::well));
    g.fillRoundedRectangle (bounds, 3.0f);

    if (playing)
    {
        g.setColour (juce::Colour (colours::sequencer).withAlpha (0.75f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.2f);
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);
    }

    // Every fourth step gets a brighter top edge, so the bar lines read.
    if (stepIndex % 4 == 0)
    {
        g.setColour (juce::Colour (colours::hairline));
        g.fillRect (bounds.getX() + 3.0f, bounds.getY() + 1.0f, bounds.getWidth() - 6.0f, 1.0f);
    }
}

void StepColumn::resized()
{
    auto area = getLocalBounds().reduced (4, 5);

    numberLabel.setBounds (area.removeFromTop (12));
    area.removeFromTop (2);

    // Everything below the note lane has a fixed height; the lane itself takes
    // whatever vertical space the pane happens to give the column.
    enableLed->setBounds (area.removeFromBottom (10));
    area.removeFromBottom (5);
    curveSlider.setBounds (area.removeFromBottom (kMiniLaneHeight));
    area.removeFromBottom (3);
    gateSlider.setBounds (area.removeFromBottom (kMiniLaneHeight));
    area.removeFromBottom (3);
    velocitySlider.setBounds (area.removeFromBottom (kMiniLaneHeight));
    area.removeFromBottom (4);
    noteLabel.setBounds (area.removeFromBottom (12));
    area.removeFromBottom (2);

    noteSlider.setBounds (area.withHeight (juce::jmax (kLaneHeight, area.getHeight())));
}

// ---------------------------------------------------------------------------

SequencerPanel::SequencerPanel (APVTS& state, std::function<int()> stepProvider)
    : currentStepProvider (std::move (stepProvider)),
      modeStrip (state, pid::seqMode, juce::Colour (colours::sequencer), kModeLabels),
      directionStrip (state, pid::seqDirection, juce::Colour (colours::sequencer), kDirectionLabels),
      rateBox (state, pid::seqDiv, juce::Colour (colours::sequencer)),
      lengthKnob (state, pid::seqLength, "Length", juce::Colour (colours::sequencer), KnobControl::Size::small),
      octaveKnob (state, pid::seqOctave, "Octave", juce::Colour (colours::sequencer), KnobControl::Size::small),
      gateKnob   (state, pid::seqGateScale, "Gate", juce::Colour (colours::sequencer), KnobControl::Size::small),
      rootKnob   (state, pid::seqRootNote, "Root", juce::Colour (colours::sequencer), KnobControl::Size::small)
{
    addAndMakeVisible (modeStrip);
    addAndMakeVisible (directionStrip);
    addAndMakeVisible (rateBox);
    addAndMakeVisible (lengthKnob);
    addAndMakeVisible (octaveKnob);
    addAndMakeVisible (gateKnob);
    addAndMakeVisible (rootKnob);

    styleCaption (modeCaption, 8.5f, juce::Justification::centredLeft);
    styleCaption (directionCaption, 8.5f, juce::Justification::centredLeft);
    styleCaption (rateCaption, 8.5f, juce::Justification::centredLeft);

    modeCaption.setText ("Mode", juce::dontSendNotification);
    directionCaption.setText ("Direction", juce::dontSendNotification);
    rateCaption.setText ("Rate", juce::dontSendNotification);

    addAndMakeVisible (modeCaption);
    addAndMakeVisible (directionCaption);
    addAndMakeVisible (rateCaption);

    for (int i = 0; i < kNumSeqSteps; ++i)
        addAndMakeVisible (columns.add (new StepColumn (state, i)));

    startTimerHz (30);
}

SequencerPanel::~SequencerPanel()
{
    stopTimer();
}

void SequencerPanel::timerCallback()
{
    const int step = currentStepProvider != nullptr ? currentStepProvider() : -1;

    if (step == shownStep)
        return;

    shownStep = step;

    for (int i = 0; i < columns.size(); ++i)
        columns[i]->setPlaying (i == step);
}

void SequencerPanel::paint (juce::Graphics& g)
{
    // Lane legend, so the three mini bars are identifiable without hovering.
    const struct { juce::uint32 colour; const char* name; } legend[] =
    {
        { colours::sequencer,  "Note" },
        { colours::label,      "Velocity" },
        { colours::shaping,    "Gate" },
        { colours::modulation, "Curve > mod source" }
    };

    auto row = getLocalBounds().removeFromBottom (14).withTrimmedLeft (2);
    g.setFont (fonts::label (8.5f));

    for (const auto& item : legend)
    {
        auto swatch = row.removeFromLeft (15).withSizeKeepingCentre (13, 5);
        g.setColour (juce::Colour (item.colour));
        g.fillRoundedRectangle (swatch.toFloat(), 2.0f);

        row.removeFromLeft (5);
        const int width = juce::jmin (juce::String (item.name).length() * 7 + 6, row.getWidth());
        g.setColour (juce::Colour (colours::labelDim));
        g.drawText (juce::String (item.name).toUpperCase(), row.removeFromLeft (width),
                    juce::Justification::centredLeft);
        row.removeFromLeft (10);
    }
}

void SequencerPanel::resized()
{
    auto area = getLocalBounds();

    // --- transport row --------------------------------------------------
    auto top = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::small) + 2);

    auto knobArea = top.removeFromRight (juce::jmin (4 * 54, top.getWidth() / 2));
    {
        juce::Component* knobs[] = { &lengthKnob, &octaveKnob, &gateKnob, &rootKnob };
        const float width = (float) knobArea.getWidth() / 4.0f;

        for (int i = 0; i < 4; ++i)
        {
            const int x = juce::roundToInt ((float) i * width);
            const int right = juce::roundToInt ((float) (i + 1) * width);
            knobs[i]->setBounds (knobArea.getX() + x, knobArea.getY(),
                                 right - x - 2, knobArea.getHeight());
        }
    }

    top.removeFromRight (10);

    const int columnWidth = juce::jmax (120, (top.getWidth() - 20) / 3);

    auto modeColumn = top.removeFromLeft (columnWidth);
    modeCaption.setBounds (modeColumn.removeFromTop (12));
    modeColumn.removeFromTop (2);
    modeStrip.setBounds (modeColumn.removeFromTop (21));

    top.removeFromLeft (10);

    auto directionColumn = top.removeFromLeft (columnWidth);
    directionCaption.setBounds (directionColumn.removeFromTop (12));
    directionColumn.removeFromTop (2);
    directionStrip.setBounds (directionColumn.removeFromTop (21));

    top.removeFromLeft (10);

    auto rateColumn = top.removeFromLeft (juce::jmin (110, top.getWidth()));
    rateCaption.setBounds (rateColumn.removeFromTop (12));
    rateColumn.removeFromTop (2);
    rateBox.setBounds (rateColumn.removeFromTop (21));

    area.removeFromTop (10);
    area.removeFromBottom (16);   // legend strip, painted

    // --- step grid ------------------------------------------------------
    const int gridWidth = juce::jmax (area.getWidth(), kColumnMinWidth * kNumSeqSteps);
    const float columnStride = (float) gridWidth / (float) kNumSeqSteps;

    for (int i = 0; i < columns.size(); ++i)
    {
        const int x = juce::roundToInt ((float) i * columnStride);
        const int right = juce::roundToInt ((float) (i + 1) * columnStride);
        columns[i]->setBounds (area.getX() + x, area.getY(), right - x - 3, area.getHeight());
    }
}

} // namespace vs::gui
