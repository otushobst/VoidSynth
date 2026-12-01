#include "DSP/FilterSlot.h"

namespace vs
{

void FilterSlot::prepare (double sampleRate)
{
    ladder.prepare (sampleRate);
    svf.prepare (sampleRate);
    comb.prepare (sampleRate);
    reset();
}

void FilterSlot::reset() noexcept
{
    ladder.reset();
    svf.reset();
    comb.reset();
}

void FilterSlot::setSettings (const FilterSettings& newSettings) noexcept
{
    settings = newSettings;

    if (! settings.enabled)
        return;

    switch (settings.type)
    {
        case FilterType::ladderLP24:
        case FilterType::ladderLP12:
        case FilterType::ladderBP:
            ladder.setParameters (settings.cutoffHz, settings.resonance, settings.drive);
            break;

        case FilterType::svfLP:
        case FilterType::svfHP:
        case FilterType::svfBP:
        case FilterType::svfNotch:
            svf.setParameters (settings.cutoffHz, settings.resonance, settings.drive);
            break;

        case FilterType::combPlus:
        case FilterType::combMinus:
            comb.setParameters (settings.cutoffHz, settings.resonance, settings.drive);
            break;

        case FilterType::numTypes:
        default:
            break;
    }
}

float FilterSlot::process (float x) noexcept
{
    if (! settings.enabled)
        return x;

    switch (settings.type)
    {
        case FilterType::ladderLP24: return ladder.process (x, LadderFilter::Mode::lp24);
        case FilterType::ladderLP12: return ladder.process (x, LadderFilter::Mode::lp12);
        case FilterType::ladderBP:   return ladder.process (x, LadderFilter::Mode::bp);

        case FilterType::svfLP:      return svf.process (x, StateVariableFilter::Mode::lowpass);
        case FilterType::svfHP:      return svf.process (x, StateVariableFilter::Mode::highpass);
        case FilterType::svfBP:      return svf.process (x, StateVariableFilter::Mode::bandpass);
        case FilterType::svfNotch:   return svf.process (x, StateVariableFilter::Mode::notch);

        case FilterType::combPlus:   return comb.process (x, true);
        case FilterType::combMinus:  return comb.process (x, false);

        case FilterType::numTypes:
        default:                     return x;
    }
}

} // namespace vs
