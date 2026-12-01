#pragma once

#include "GUI/Widgets.h"
#include <memory>
#include <vector>

namespace vs::gui
{

/** Live ADSR sketch. Segment widths are logarithmic in time, which is how the
    knobs behave, so the drawing tracks the feel of the control rather than the
    raw milliseconds. */
class EnvelopeDisplay final : public juce::Component
{
public:
    EnvelopeDisplay (APVTS& state,
                     const juce::String& attackID, const juce::String& decayID,
                     const juce::String& sustainID, const juce::String& releaseID,
                     juce::Colour accent);

    void paint (juce::Graphics&) override;

private:
    juce::Colour accentColour;
    float attackMs = 5.0f, decayMs = 300.0f, sustain = 0.8f, releaseMs = 200.0f;

    std::vector<std::unique_ptr<juce::ParameterAttachment>> attachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnvelopeDisplay)
};

// ---------------------------------------------------------------------------

class EnvelopePanel final : public ModulePanel
{
public:
    EnvelopePanel (APVTS& state, const juce::String& title,
                   const juce::String& attackID, const juce::String& decayID,
                   const juce::String& sustainID, const juce::String& releaseID);

protected:
    void layoutContent (juce::Rectangle<int> area) override;

private:
    EnvelopeDisplay display;
    KnobControl attackKnob, decayKnob, sustainKnob, releaseKnob;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnvelopePanel)
};

// ---------------------------------------------------------------------------

/** LFO 1 is per voice and can key sync; LFO 2 is global and cannot. The panel
    takes that difference as a constructor flag rather than two near-identical
    classes. */
class LfoPanel final : public ModulePanel
{
public:
    LfoPanel (APVTS& state, int lfoIndex);

protected:
    void layoutContent (juce::Rectangle<int> area) override;

private:
    bool perVoice;

    ChoiceStrip waveStrip;
    KnobControl rateKnob;
    std::unique_ptr<KnobControl> delayKnob;
    ParamToggle syncToggle;
    ChoiceCombo divisionBox;
    std::unique_ptr<ParamToggle> keySyncToggle;
    juce::Label divisionCaption;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LfoPanel)
};

} // namespace vs::gui
