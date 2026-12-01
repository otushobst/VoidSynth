#include "GUI/FilterPanel.h"

namespace vs::gui
{

namespace
{
    constexpr double kMinDisplayHz = 20.0;
    constexpr double kMaxDisplayHz = 20000.0;
    constexpr float  kMinDisplayDb = -42.0f;
    constexpr float  kMaxDisplayDb = 18.0f;

    float dbToY (float db, float top, float bottom)
    {
        const float normalised = juce::jlimit (0.0f, 1.0f,
                                               (db - kMinDisplayDb) / (kMaxDisplayDb - kMinDisplayDb));
        return juce::jmap (normalised, bottom, top);
    }
}

FilterResponseDisplay::FilterResponseDisplay (APVTS& state, int slotIndex, juce::Colour accent)
    : accentColour (accent)
{
    const auto attach = [&state] (const juce::String& id, auto&& callback)
    {
        std::unique_ptr<juce::ParameterAttachment> attachment;

        if (auto* parameter = state.getParameter (id))
        {
            attachment = std::make_unique<juce::ParameterAttachment> (*parameter, callback);
            attachment->sendInitialUpdate();
        }

        return attachment;
    };

    typeAttachment = attach (pid::filter (slotIndex, pid::filterParam::type),
                             [this] (float v)
                             {
                                 type = (FilterType) juce::jlimit (0, (int) FilterType::numTypes - 1,
                                                                   juce::roundToInt (v));
                                 repaint();
                             });

    cutoffAttachment = attach (pid::filter (slotIndex, pid::filterParam::cutoff),
                               [this] (float v) { cutoff = v; repaint(); });

    resoAttachment = attach (pid::filter (slotIndex, pid::filterParam::reso),
                             [this] (float v) { resonance = v; repaint(); });
}

float FilterResponseDisplay::magnitudeAt (double frequency) const
{
    const double fc = juce::jmax (20.0, (double) cutoff);
    const double q = 0.5 + (double) resonance * 9.5;

    // Two-pole prototype, evaluated on the normalised frequency axis.
    const double r = frequency / fc;
    const double rr = r * r;
    const double realPart = 1.0 - rr;
    const double imagPart = r / q;
    const double twoPole = 1.0 / std::sqrt (realPart * realPart + imagPart * imagPart);

    switch (type)
    {
        case FilterType::ladderLP24:
            return (float) (twoPole * twoPole);

        case FilterType::ladderLP12:
        case FilterType::svfLP:
            return (float) twoPole;

        case FilterType::svfHP:
        {
            const double inverse = 1.0 / juce::jmax (1.0e-6, r);
            const double ii = inverse * inverse;
            const double re = 1.0 - ii;
            const double im = inverse / q;
            return (float) (1.0 / std::sqrt (re * re + im * im));
        }

        case FilterType::ladderBP:
        case FilterType::svfBP:
            return (float) (imagPart * twoPole * (1.0 + (double) resonance * 2.0));

        case FilterType::svfNotch:
            return (float) (std::abs (realPart) * twoPole);

        case FilterType::combPlus:
        case FilterType::combMinus:
        {
            // A feedback comb's peaks sit at multiples of the comb frequency,
            // or halfway between them when the feedback is inverted.
            const double k = (double) resonance * 0.97;
            const double phase = juce::MathConstants<double>::twoPi * frequency / fc
                                   + (type == FilterType::combMinus ? juce::MathConstants<double>::pi : 0.0);
            const double denom = std::sqrt (1.0 - 2.0 * k * std::cos (phase) + k * k);
            return (float) (0.4 / juce::jmax (1.0e-4, denom));
        }

        case FilterType::numTypes:
        default:
            return 1.0f;
    }
}

void FilterResponseDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (colours::well));
    g.fillRoundedRectangle (bounds, 3.0f);

    const auto plot = bounds.reduced (2.0f);

    // cutoff marker
    {
        const double normalised = std::log (juce::jlimit (kMinDisplayHz, kMaxDisplayHz, (double) cutoff)
                                              / kMinDisplayHz)
                                    / std::log (kMaxDisplayHz / kMinDisplayHz);
        const float x = juce::jmap ((float) normalised, plot.getX(), plot.getRight());
        g.setColour (juce::Colour (colours::track));
        g.fillRect (x - 0.5f, plot.getY(), 1.0f, plot.getHeight());
    }

    // 0 dB line
    {
        const float y = dbToY (0.0f, plot.getY(), plot.getBottom());
        g.setColour (juce::Colour (colours::track).withAlpha (0.7f));
        g.fillRect (plot.getX(), y - 0.5f, plot.getWidth(), 1.0f);
    }

    juce::Path trace;
    const int steps = juce::jmax (8, (int) plot.getWidth());

    for (int i = 0; i <= steps; ++i)
    {
        const double proportion = (double) i / (double) steps;
        const double frequency = kMinDisplayHz * std::pow (kMaxDisplayHz / kMinDisplayHz, proportion);

        const float db = juce::Decibels::gainToDecibels (magnitudeAt (frequency), kMinDisplayDb);
        const float x = juce::jmap ((float) proportion, plot.getX(), plot.getRight());
        const float y = dbToY (db, plot.getY(), plot.getBottom());

        if (i == 0)
            trace.startNewSubPath (x, y);
        else
            trace.lineTo (x, y);
    }

    auto filled = trace;
    filled.lineTo (plot.getRight(), plot.getBottom());
    filled.lineTo (plot.getX(), plot.getBottom());
    filled.closeSubPath();

    g.setColour (accentColour.withAlpha (0.12f));
    g.fillPath (filled);

    g.setColour (accentColour);
    g.strokePath (trace, juce::PathStrokeType (1.6f));

    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 3.0f, 1.0f);
}

// ---------------------------------------------------------------------------

FilterPanel::FilterPanel (APVTS& state, int slotIndex)
    : ModulePanel ("Filter " + juce::String (slotIndex + 1), juce::Colour (colours::shaping)),
      typeBox (state, pid::filter (slotIndex, pid::filterParam::type), getAccent()),
      response (state, slotIndex, getAccent()),
      cutoffKnob (state, pid::filter (slotIndex, pid::filterParam::cutoff), "Cutoff",
                  getAccent(), KnobControl::Size::large),
      resoKnob   (state, pid::filter (slotIndex, pid::filterParam::reso),  "Reso", getAccent()),
      driveKnob  (state, pid::filter (slotIndex, pid::filterParam::drive), "Drive", getAccent()),
      envKnob    (state, pid::filter (slotIndex, pid::filterParam::envAmt), "Env Amt",
                  getAccent(), KnobControl::Size::small),
      keyTrackKnob (state, pid::filter (slotIndex, pid::filterParam::keyTrack), "Kbd",
                    getAccent(), KnobControl::Size::small)
{
    addPowerLed (state, pid::filter (slotIndex, pid::filterParam::on));

    addAndMakeVisible (typeBox);
    addAndMakeVisible (response);
    addAndMakeVisible (cutoffKnob);
    addAndMakeVisible (resoKnob);
    addAndMakeVisible (driveKnob);
    addAndMakeVisible (envKnob);
    addAndMakeVisible (keyTrackKnob);
}

void FilterPanel::layoutContent (juce::Rectangle<int> area)
{
    typeBox.setBounds (area.removeFromTop (22));
    area.removeFromTop (6);

    response.setBounds (area.removeFromTop (46));
    area.removeFromTop (7);

    auto mainRow = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::large));
    const int third = mainRow.getWidth() / 3;
    cutoffKnob.setBounds (mainRow.removeFromLeft (third).withTrimmedRight (2));
    resoKnob.setBounds (mainRow.removeFromLeft (third).withTrimmedRight (2));
    driveKnob.setBounds (mainRow);

    area.removeFromTop (4);

    auto lowerRow = area.removeFromTop (KnobControl::preferredHeight (KnobControl::Size::small));
    envKnob.setBounds (lowerRow.removeFromLeft (third).withTrimmedRight (2));
    keyTrackKnob.setBounds (lowerRow.removeFromLeft (third));
}

} // namespace vs::gui
