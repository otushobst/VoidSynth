#pragma once

#include "Parameters/ParamIDs.h"
#include "DSP/LadderFilter.h"
#include "DSP/StateVariableFilter.h"
#include "DSP/CombFilter.h"

namespace vs
{

/** Fully modulated filter values for one control block. */
struct FilterSettings
{
    bool       enabled   = false;
    FilterType type      = FilterType::ladderLP24;
    float      cutoffHz  = 1000.0f;
    float      resonance = 0.0f;   // 0..1
    float      drive     = 0.0f;   // 0..1
};

/** A filter slot that can be any of the available types.

    All three engines are kept resident so switching type mid-note is a
    discontinuity in the signal, not in the state — the same deal Thor's
    swappable slots give you. */
class FilterSlot
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    /** Call once per control block, before the sample loop. */
    void setSettings (const FilterSettings& newSettings) noexcept;

    float process (float x) noexcept;

private:
    FilterSettings settings;

    LadderFilter        ladder;
    StateVariableFilter svf;
    CombFilter          comb;
};

} // namespace vs
