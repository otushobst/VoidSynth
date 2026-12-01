#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace vs
{

/** Builds the complete VoidSynth parameter tree. */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

} // namespace vs
