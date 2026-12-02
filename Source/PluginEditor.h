#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>   // MidiKeyboardComponent
#include "PluginProcessor.h"
#include "GUI/VoidLookAndFeel.h"
#include "GUI/Widgets.h"
#include "GUI/OscillatorPanel.h"
#include "GUI/FilterPanel.h"
#include "GUI/ModulationPanel.h"
#include "GUI/ModMatrixPanel.h"
#include "GUI/SequencerPanel.h"
#include "GUI/GlobalPanel.h"
#include <memory>

namespace vs
{

/** Title bar: wordmark, live engine readouts and a voice activity meter. */
class HeaderBar final : public juce::Component,
                        private juce::Timer
{
public:
    explicit HeaderBar (const VoidSynthProcessor& processorToWatch);
    ~HeaderBar() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    const VoidSynthProcessor& processor;
    int voices = 0;
    double tempo = 120.0;
    int step = -1;
};

/** The three envelopes, both LFOs and the routing module, grouped as one tab. */
class ModulationTab final : public juce::Component
{
public:
    explicit ModulationTab (gui::APVTS& state);

    void resized() override;

private:
    gui::EnvelopePanel ampEnvPanel, filterEnvPanel, modEnvPanel;
    gui::LfoPanel lfo1Panel, lfo2Panel;
    gui::RoutingPanel routingPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModulationTab)
};

// ---------------------------------------------------------------------------

/** The panel is laid out at a fixed logical size and scaled to the window, so
    a user can make it as large or small as their screen allows without the
    layout having to be re-thought at every size. */
class VoidSynthEditor final : public juce::AudioProcessorEditor
{
public:
    explicit VoidSynthEditor (VoidSynthProcessor&);
    ~VoidSynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 1180;
    static constexpr int panelHeight = 1030;

    /** Extra height for the on-screen keyboard, which only the standalone
        build shows — a plugin already has the host's keyboard. */
    static constexpr int keyboardStripHeight = 66;

private:
    class Content final : public juce::Component
    {
    public:
        Content (VoidSynthProcessor& processor, bool withKeyboard);

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        HeaderBar header;
        std::unique_ptr<juce::MidiKeyboardComponent> keyboard;
        juce::OwnedArray<gui::OscillatorPanel> oscPanels;
        juce::OwnedArray<gui::FilterPanel> filterPanels;
        gui::VoicePanel voicePanel;

        juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
        ModulationTab modulationTab;
        gui::ModMatrixPanel matrixTab;
        gui::SequencerPanel sequencerTab;

        juce::Label footerLabel;
    };

    int designHeight = panelHeight;

    // The look and feel has to be installed before any child widget is built,
    // so the content is created in the constructor body rather than inline.
    gui::VoidLookAndFeel lookAndFeel;
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tooltips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoidSynthEditor)
};

} // namespace vs
