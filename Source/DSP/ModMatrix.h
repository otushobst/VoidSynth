#pragma once

#include "Parameters/ParamIDs.h"
#include <array>

namespace vs
{

/** One row of the matrix: a source, scaled by a second source, routed to a
    destination. The scale input is what makes the matrix expressive rather
    than a fixed patch — mod wheel into "LFO 1 > pitch" amount, for instance. */
struct ModSlotConfig
{
    ModSource source = ModSource::none;
    ModDest   dest   = ModDest::none;
    float     amount = 0.0f;              // -1 .. 1
    ModSource scale  = ModSource::none;
};

/** Current value of every modulation source, for one voice, this block.

    Conventions: envelopes, velocity, wheels and pressure are unipolar 0..1;
    LFOs, key track, bend, sequencer curve and note random are bipolar -1..1. */
struct ModSourceValues
{
    std::array<float, (size_t) ModSource::numSources> values {};

    float& operator[] (ModSource s) noexcept             { return values[(size_t) s]; }
    float  operator[] (ModSource s) const noexcept       { return values[(size_t) s]; }

    void clear() noexcept
    {
        values.fill (0.0f);
        values[(size_t) ModSource::constant] = 1.0f;
    }
};

/** Summed modulation arriving at each destination. Units are per-destination
    and documented where the voice consumes them. */
struct ModDestValues
{
    std::array<float, (size_t) ModDest::numDests> values {};

    float operator[] (ModDest d) const noexcept { return values[(size_t) d]; }

    void clear() noexcept { values.fill (0.0f); }

    void add (ModDest d, float v) noexcept { values[(size_t) d] += v; }
};

class ModMatrix
{
public:
    void setSlot (int index, const ModSlotConfig& config) noexcept;
    const ModSlotConfig& getSlot (int index) const noexcept;

    /** Accumulates every active row into `dests`, which must be cleared first. */
    void apply (const ModSourceValues& sources, ModDestValues& dests) const noexcept;

private:
    std::array<ModSlotConfig, (size_t) kNumModSlots> slots {};
};

} // namespace vs
