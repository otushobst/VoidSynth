#pragma once

#include "GUI/Widgets.h"

namespace vs::gui
{

/** Voice allocation, glide, bend range, velocity sensitivity and master level. */
class VoicePanel final : public ModulePanel
{
public:
    explicit VoicePanel (APVTS& state);

protected:
    void layoutContent (juce::Rectangle<int> area) override;

private:
    KnobControl polyKnob, glideKnob, bendKnob;
    ChoiceStrip glideStrip;
    KnobControl velocityKnob, masterKnob;
    juce::Label glideCaption;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoicePanel)
};

// ---------------------------------------------------------------------------

/** How the two filter slots are wired together, plus the post-filter shaper. */
class RoutingPanel final : public ModulePanel
{
public:
    explicit RoutingPanel (APVTS& state);

protected:
    void layoutContent (juce::Rectangle<int> area) override;

private:
    ChoiceStrip routingStrip;
    KnobControl balanceKnob, shaperDriveKnob;
    ParamToggle shaperToggle;
    juce::Label explanation;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoutingPanel)
};

} // namespace vs::gui
