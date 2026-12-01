#include "DSP/ModMatrix.h"
#include <juce_core/juce_core.h>

namespace vs
{

void ModMatrix::setSlot (int index, const ModSlotConfig& config) noexcept
{
    jassert (juce::isPositiveAndBelow (index, kNumModSlots));
    slots[(size_t) index] = config;
}

const ModSlotConfig& ModMatrix::getSlot (int index) const noexcept
{
    jassert (juce::isPositiveAndBelow (index, kNumModSlots));
    return slots[(size_t) index];
}

void ModMatrix::apply (const ModSourceValues& sources, ModDestValues& dests) const noexcept
{
    for (const auto& slot : slots)
    {
        if (slot.source == ModSource::none || slot.dest == ModDest::none)
            continue;

        if (std::abs (slot.amount) < 1.0e-5f)
            continue;

        float v = sources[slot.source] * slot.amount;

        if (slot.scale != ModSource::none)
            v *= sources[slot.scale];

        if (slot.dest == ModDest::allOscPitch)
        {
            dests.add (ModDest::osc1Pitch, v);
            dests.add (ModDest::osc2Pitch, v);
            dests.add (ModDest::osc3Pitch, v);
        }
        else
        {
            dests.add (slot.dest, v);
        }
    }
}

} // namespace vs
