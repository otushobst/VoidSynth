#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters/ParamIDs.h"
#include "DSP/SynthEngine.h"
#include <array>
#include <atomic>

namespace vs
{

class VoidSynthProcessor final : public juce::AudioProcessor
{
public:
    VoidSynthProcessor();
    ~VoidSynthProcessor() override = default;

    // --- AudioProcessor -------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VoidSynth"; }

    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- editor access ---------------------------------------------------
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return apvts; }

    /** Shared with the editor's on-screen keyboard. Notes clicked there are
        merged into the incoming MIDI stream, which is the only way to play the
        standalone build without a controller attached. */
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    /** Current sequencer step, for the GUI playhead. -1 when not running. */
    int getCurrentSequencerStep() const noexcept { return displayStep.load(); }
    int getActiveVoiceCount() const noexcept     { return displayVoices.load(); }
    double getHostTempo() const noexcept         { return displayTempo.load(); }

private:
    void cacheParameterPointers();
    void updateSnapshot (double bpm);

    /** Raw APVTS value, already normalised out of the way — these are plain
        parameter values, read once per block on the audio thread. */
    struct OscPointers
    {
        std::atomic<float>* enabled  = nullptr;
        std::atomic<float>* type     = nullptr;
        std::atomic<float>* wave     = nullptr;
        std::atomic<float>* octave   = nullptr;
        std::atomic<float>* semi     = nullptr;
        std::atomic<float>* fine     = nullptr;
        std::atomic<float>* shape    = nullptr;
        std::atomic<float>* modAmount = nullptr;
        std::atomic<float>* sync     = nullptr;
        std::atomic<float>* level    = nullptr;
        std::atomic<float>* pan      = nullptr;
        std::atomic<float>* keyTrack = nullptr;
    };

    struct FilterPointers
    {
        std::atomic<float>* enabled   = nullptr;
        std::atomic<float>* type      = nullptr;
        std::atomic<float>* cutoff    = nullptr;
        std::atomic<float>* resonance = nullptr;
        std::atomic<float>* drive     = nullptr;
        std::atomic<float>* envAmount = nullptr;
        std::atomic<float>* keyTrack  = nullptr;
    };

    struct EnvPointers
    {
        std::atomic<float>* attack  = nullptr;
        std::atomic<float>* decay   = nullptr;
        std::atomic<float>* sustain = nullptr;
        std::atomic<float>* release = nullptr;
    };

    struct LfoPointers
    {
        std::atomic<float>* wave     = nullptr;
        std::atomic<float>* rate     = nullptr;
        std::atomic<float>* sync     = nullptr;
        std::atomic<float>* division = nullptr;
        std::atomic<float>* delay    = nullptr;
        std::atomic<float>* keySync  = nullptr;
    };

    struct ModSlotPointers
    {
        std::atomic<float>* source = nullptr;
        std::atomic<float>* dest   = nullptr;
        std::atomic<float>* amount = nullptr;
        std::atomic<float>* scale  = nullptr;
    };

    struct StepPointers
    {
        std::atomic<float>* enabled  = nullptr;
        std::atomic<float>* note     = nullptr;
        std::atomic<float>* velocity = nullptr;
        std::atomic<float>* gate     = nullptr;
        std::atomic<float>* curve    = nullptr;
    };

    struct GlobalPointers
    {
        std::atomic<float>* masterVolume  = nullptr;
        std::atomic<float>* polyphony     = nullptr;
        std::atomic<float>* glideMode     = nullptr;
        std::atomic<float>* glideTime     = nullptr;
        std::atomic<float>* bendRange     = nullptr;
        std::atomic<float>* velSensAmp    = nullptr;
        std::atomic<float>* filterRouting = nullptr;
        std::atomic<float>* filterBalance = nullptr;
        std::atomic<float>* shaperOn      = nullptr;
        std::atomic<float>* shaperDrive   = nullptr;

        std::atomic<float>* seqMode      = nullptr;
        std::atomic<float>* seqDirection = nullptr;
        std::atomic<float>* seqLength    = nullptr;
        std::atomic<float>* seqDiv       = nullptr;
        std::atomic<float>* seqOctave    = nullptr;
        std::atomic<float>* seqGateScale = nullptr;
        std::atomic<float>* seqRootNote  = nullptr;
    };

    juce::AudioProcessorValueTreeState apvts;
    SynthEngine engine;
    juce::MidiKeyboardState keyboardState;

    GlobalPointers  globalPointers;
    EnvPointers     ampEnvPointers, filterEnvPointers, modEnvPointers;
    LfoPointers     lfo1Pointers, lfo2Pointers;
    std::array<OscPointers,     (size_t) kNumOscillators> oscPointers {};
    std::array<FilterPointers,  (size_t) kNumFilters>     filterPointers {};
    std::array<ModSlotPointers, (size_t) kNumModSlots>    modPointers {};
    std::array<StepPointers,    (size_t) kNumSeqSteps>    stepPointers {};

    std::atomic<int>    displayStep { -1 };
    std::atomic<int>    displayVoices { 0 };
    std::atomic<double> displayTempo { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoidSynthProcessor)
};

} // namespace vs
