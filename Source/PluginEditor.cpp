#include "PluginEditor.h"
#include <initializer_list>
#include <vector>

namespace vs
{

using namespace gui;

namespace
{
    constexpr int kOuterPad = 14;
    constexpr int kTopPad = 12;
    constexpr int kBottomPad = 10;
    constexpr int kGap = 10;

    constexpr int kHeaderHeight = 52;
    constexpr int kOscRowHeight = 278;
    constexpr int kFilterRowHeight = 256;
    constexpr int kFooterHeight = 26;

    /** Lays components out as equal columns with a gap between them.

        The element type is fixed to Component* so a braced list of differently
        typed panels converts on the way in. */
    void layoutColumns (juce::Rectangle<int> area, std::initializer_list<juce::Component*> items,
                        int gap = kGap)
    {
        const int count = (int) items.size();
        if (count == 0)
            return;

        const int totalGap = gap * (count - 1);
        const float width = (float) (area.getWidth() - totalGap) / (float) count;
        int i = 0;

        for (auto* item : items)
        {
            const int x = area.getX() + juce::roundToInt ((float) i * (width + (float) gap));
            item->setBounds (x, area.getY(), juce::roundToInt (width), area.getHeight());
            ++i;
        }
    }

    /** Same geometry, for a run-time list of panels. */
    void layoutColumns (juce::Rectangle<int> area, const std::vector<juce::Component*>& items,
                        int gap = kGap)
    {
        const int count = (int) items.size();
        if (count == 0)
            return;

        const int totalGap = gap * (count - 1);
        const float width = (float) (area.getWidth() - totalGap) / (float) count;

        for (int i = 0; i < count; ++i)
        {
            const int x = area.getX() + juce::roundToInt ((float) i * (width + (float) gap));
            items[(size_t) i]->setBounds (x, area.getY(), juce::roundToInt (width), area.getHeight());
        }
    }
}

// ---------------------------------------------------------------------------
// HeaderBar
// ---------------------------------------------------------------------------

HeaderBar::HeaderBar (const VoidSynthProcessor& processorToWatch)
    : processor (processorToWatch)
{
    startTimerHz (15);
}

HeaderBar::~HeaderBar()
{
    stopTimer();
}

void HeaderBar::timerCallback()
{
    const int newVoices = processor.getActiveVoiceCount();
    const double newTempo = processor.getHostTempo();
    const int newStep = processor.getCurrentSequencerStep();

    if (newVoices == voices && newStep == step
        && juce::approximatelyEqual (newTempo, tempo))
        return;

    voices = newVoices;
    tempo = newTempo;
    step = newStep;
    repaint();
}

void HeaderBar::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1b2428), bounds.toFloat().getTopLeft(),
                                             juce::Colour (0xff121a1d), bounds.toFloat().getBottomLeft(),
                                             false));
    g.fillRoundedRectangle (bounds.toFloat(), 5.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f), 5.0f, 1.0f);

    auto area = bounds.reduced (16, 0);

    // --- wordmark -------------------------------------------------------
    {
        auto markArea = area.removeFromLeft (260);

        const auto dot = juce::Rectangle<float> (8.0f, 8.0f)
                           .withCentre ({ (float) markArea.getX() + 4.0f,
                                          (float) markArea.getCentreY() });
        g.setColour (juce::Colour (colours::source).withAlpha (0.35f));
        g.fillEllipse (dot.expanded (3.5f));
        g.setColour (juce::Colour (colours::source));
        g.fillEllipse (dot);

        markArea.removeFromLeft (20);

        g.setColour (juce::Colour (colours::text));
        g.setFont (fonts::display (17.0f));
        g.drawText ("VOIDSYNTH", markArea.removeFromLeft (168),
                    juce::Justification::centredLeft);

        g.setColour (juce::Colour (colours::labelDim));
        g.setFont (fonts::mono (10.0f));
        g.drawText ("0.1.0", markArea, juce::Justification::centredLeft);
    }

    // --- voice meter ----------------------------------------------------
    {
        auto meterArea = area.removeFromRight (16 * 11).reduced (0, 17);

        for (int i = 0; i < kMaxVoices; ++i)
        {
            const auto cell = juce::Rectangle<int> (meterArea.getX() + i * 11, meterArea.getY(),
                                                    7, meterArea.getHeight()).toFloat();
            const bool lit = i < voices;

            if (lit)
            {
                g.setColour (juce::Colour (colours::source).withAlpha (0.3f));
                g.fillRoundedRectangle (cell.expanded (1.5f), 2.0f);
            }

            g.setColour (lit ? juce::Colour (colours::source) : juce::Colour (colours::ledOff));
            g.fillRoundedRectangle (cell, 2.0f);
        }

        g.setColour (juce::Colour (colours::labelDim));
        g.setFont (fonts::label (8.5f));
        g.drawText ("VOICES", area.removeFromRight (56), juce::Justification::centredRight);
    }

    area.removeFromRight (18);

    // --- readouts -------------------------------------------------------
    const auto drawReadout = [&g] (juce::Rectangle<int> cell,
                                   const juce::String& caption, const juce::String& value)
    {
        g.setColour (juce::Colour (colours::labelDim));
        g.setFont (fonts::label (8.5f));
        g.drawText (caption, cell.removeFromTop (14), juce::Justification::centredLeft);

        g.setColour (juce::Colour (colours::text));
        g.setFont (fonts::mono (13.0f));
        g.drawText (value, cell, juce::Justification::topLeft);
    };

    auto readouts = area.removeFromRight (juce::jmin (210, area.getWidth())).reduced (0, 11);
    drawReadout (readouts.removeFromLeft (84), "TEMPO", juce::String (tempo, 1));
    drawReadout (readouts.removeFromLeft (84), "SEQ STEP",
                 step < 0 ? juce::String ("--") : juce::String (step + 1).paddedLeft ('0', 2));
}

// ---------------------------------------------------------------------------
// ModulationTab
// ---------------------------------------------------------------------------

ModulationTab::ModulationTab (gui::APVTS& state)
    : ampEnvPanel    (state, "Amp Env",    pid::ampAttack, pid::ampDecay, pid::ampSustain, pid::ampRelease),
      filterEnvPanel (state, "Filter Env", pid::fltAttack, pid::fltDecay, pid::fltSustain, pid::fltRelease),
      modEnvPanel    (state, "Mod Env",    pid::modAttack, pid::modDecay, pid::modSustain, pid::modRelease),
      lfo1Panel (state, 0),
      lfo2Panel (state, 1),
      routingPanel (state)
{
    addAndMakeVisible (ampEnvPanel);
    addAndMakeVisible (filterEnvPanel);
    addAndMakeVisible (modEnvPanel);
    addAndMakeVisible (lfo1Panel);
    addAndMakeVisible (lfo2Panel);
    addAndMakeVisible (routingPanel);
}

void ModulationTab::resized()
{
    auto area = getLocalBounds();
    const int rowHeight = (area.getHeight() - kGap) / 2;

    layoutColumns (area.removeFromTop (rowHeight),
                   { &ampEnvPanel, &filterEnvPanel, &modEnvPanel });

    area.removeFromTop (kGap);

    layoutColumns (area.removeFromTop (rowHeight),
                   { &lfo1Panel, &lfo2Panel, &routingPanel });
}

// ---------------------------------------------------------------------------
// Content
// ---------------------------------------------------------------------------

VoidSynthEditor::Content::Content (VoidSynthProcessor& processorToUse, bool withKeyboard)
    : header (processorToUse),
      voicePanel (processorToUse.getValueTreeState()),
      modulationTab (processorToUse.getValueTreeState()),
      matrixTab (processorToUse.getValueTreeState()),
      // Captured as a pointer by value: the closure outlives this constructor,
      // so it must not hold a reference to the parameter.
      sequencerTab (processorToUse.getValueTreeState(),
                    [owner = &processorToUse] { return owner->getCurrentSequencerStep(); })
{
    auto& state = processorToUse.getValueTreeState();

    addAndMakeVisible (header);

    for (int i = 0; i < kNumOscillators; ++i)
        addAndMakeVisible (oscPanels.add (new OscillatorPanel (state, i)));

    for (int i = 0; i < kNumFilters; ++i)
        addAndMakeVisible (filterPanels.add (new FilterPanel (state, i)));

    addAndMakeVisible (voicePanel);

    tabs.setOutline (0);
    tabs.setTabBarDepth (28);
    tabs.addTab ("Modulation", juce::Colour (colours::module), &modulationTab, false);
    tabs.addTab ("Mod Matrix", juce::Colour (colours::module), &matrixTab, false);
    tabs.addTab ("Sequencer",  juce::Colour (colours::module), &sequencerTab, false);
    tabs.setCurrentTabIndex (2);
    addAndMakeVisible (tabs);

    styleCaption (footerLabel, 8.5f, juce::Justification::centredRight);
    footerLabel.setText ("Osc 1 \xc2\xb7 2 \xc2\xb7 3  \xe2\x86\x92  Filter 1  \xe2\x86\x92  Filter 2"
                         "  \xe2\x86\x92  Shaper  \xe2\x86\x92  Amp",
                         juce::dontSendNotification);
    addAndMakeVisible (footerLabel);

    if (withKeyboard)
    {
        keyboard = std::make_unique<juce::MidiKeyboardComponent> (
            processorToUse.getKeyboardState(),
            juce::MidiKeyboardComponent::horizontalKeyboard);

        keyboard->setKeyWidth (22.0f);
        keyboard->setAvailableRange (24, 108);   // C1 .. C8
        keyboard->setLowestVisibleKey (36);      // opens on C2
        keyboard->setScrollButtonsVisible (true);
        keyboard->setOctaveForMiddleC (4);

        using KB = juce::MidiKeyboardComponent;
        keyboard->setColour (KB::whiteNoteColourId,           juce::Colour (0xffc8d3d7));
        keyboard->setColour (KB::blackNoteColourId,           juce::Colour (0xff10171a));
        keyboard->setColour (KB::keySeparatorLineColourId,    juce::Colour (0xff000000));
        keyboard->setColour (KB::mouseOverKeyOverlayColourId, juce::Colour (colours::source).withAlpha (0.35f));
        keyboard->setColour (KB::keyDownOverlayColourId,      juce::Colour (colours::source).withAlpha (0.75f));
        keyboard->setColour (KB::textLabelColourId,           juce::Colour (0xff5a686e));

        // Lets the computer keyboard play notes in the standalone window.
        keyboard->setWantsKeyboardFocus (true);
        addAndMakeVisible (*keyboard);
    }
}

void VoidSynthEditor::Content::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff131a1e), bounds.getCentreX(), -120.0f,
                                             juce::Colour (0xff0b0f12), bounds.getCentreX(),
                                             bounds.getBottom(), true));
    g.fillRect (bounds);
}

void VoidSynthEditor::Content::resized()
{
    auto area = getLocalBounds().reduced (kOuterPad, 0)
                                .withTrimmedTop (kTopPad)
                                .withTrimmedBottom (kBottomPad);

    header.setBounds (area.removeFromTop (kHeaderHeight));
    area.removeFromTop (kGap);

    {
        std::vector<juce::Component*> columns;
        for (auto* panel : oscPanels)
            columns.push_back (panel);

        layoutColumns (area.removeFromTop (kOscRowHeight), columns);
    }

    area.removeFromTop (kGap);

    {
        std::vector<juce::Component*> columns;
        for (auto* panel : filterPanels)
            columns.push_back (panel);
        columns.push_back (&voicePanel);

        layoutColumns (area.removeFromTop (kFilterRowHeight), columns);
    }

    area.removeFromTop (kGap);

    if (keyboard != nullptr)
    {
        keyboard->setBounds (area.removeFromBottom (VoidSynthEditor::keyboardStripHeight - kGap));
        area.removeFromBottom (kGap);
    }

    footerLabel.setBounds (area.removeFromBottom (kFooterHeight));
    area.removeFromBottom (4);

    tabs.setBounds (area);
}

// ---------------------------------------------------------------------------
// VoidSynthEditor
// ---------------------------------------------------------------------------

VoidSynthEditor::VoidSynthEditor (VoidSynthProcessor& processorToUse)
    : juce::AudioProcessorEditor (&processorToUse)
{
    setLookAndFeel (&lookAndFeel);

    // Only the standalone needs its own keyboard; inside a host you already
    // have one, and the strip would just eat panel space.
    const bool withKeyboard = processorToUse.wrapperType
                                == juce::AudioProcessor::wrapperType_Standalone;
    designHeight = panelHeight + (withKeyboard ? keyboardStripHeight : 0);

    content = std::make_unique<Content> (processorToUse, withKeyboard);
    content->setSize (designWidth, designHeight);
    addAndMakeVisible (*content);

    // Added last so it sits above the panel.
    tooltips = std::make_unique<juce::TooltipWindow> (this, 650);

    setResizable (true, true);
    setResizeLimits (designWidth / 2, designHeight / 2, designWidth * 2, designHeight * 2);

    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio ((double) designWidth / (double) designHeight);

    setSize (juce::roundToInt (designWidth * 0.86), juce::roundToInt (designHeight * 0.86));
}

VoidSynthEditor::~VoidSynthEditor()
{
    setLookAndFeel (nullptr);
}

void VoidSynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (gui::colours::panel));
}

void VoidSynthEditor::resized()
{
    if (content == nullptr)
        return;

    const double scale = juce::jmin ((double) getWidth() / (double) designWidth,
                                     (double) getHeight() / (double) designHeight);

    content->setTransform (juce::AffineTransform::scale ((float) scale));

    // The transform scales around the origin, so the untransformed bounds stay
    // at the design size and only the on-screen footprint changes.
    content->setBounds (0, 0, designWidth, designHeight);
}

} // namespace vs
