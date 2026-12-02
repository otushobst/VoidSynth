cmake_minimum_required(VERSION 3.22)

project(VoidSynth VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if (MSVC)
    # /MP speeds up the whole build including JUCE; warning levels are set
    # per-target further down so JUCE's own sources stay quiet.
    add_compile_options(/MP)
    # Static CRT so the VST3 runs on machines without the VC++ redist installed.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "Build architectures")
endif()

# ---------------------------------------------------------------------------
# JUCE
# ---------------------------------------------------------------------------
include(FetchContent)

set(VOIDSYNTH_JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag to build against")

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        ${VOIDSYNTH_JUCE_TAG}
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)

FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------------------
# Plugin target
# ---------------------------------------------------------------------------
set(VOIDSYNTH_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND VOIDSYNTH_FORMATS AU)
endif()

juce_add_plugin(VoidSynth
    PRODUCT_NAME                "VoidSynth"
    COMPANY_NAME                "Void Audio"
    BUNDLE_ID                   "com.voidaudio.voidsynth"
    PLUGIN_MANUFACTURER_CODE    Vdau
    PLUGIN_CODE                 Vsy1
    FORMATS                     ${VOIDSYNTH_FORMATS}
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    # A synth records nothing, so the standalone must not ask macOS for the
    # microphone on first launch.
    MICROPHONE_PERMISSION_ENABLED FALSE
    CAMERA_PERMISSION_ENABLED     FALSE
    VST3_CATEGORIES             Instrument Synth
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice)

target_sources(VoidSynth PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters/ParameterLayout.cpp
    Source/DSP/Oscillator.cpp
    Source/DSP/LadderFilter.cpp
    Source/DSP/StateVariableFilter.cpp
    Source/DSP/CombFilter.cpp
    Source/DSP/FilterSlot.cpp
    Source/DSP/Envelope.cpp
    Source/DSP/LFO.cpp
    Source/DSP/ModMatrix.cpp
    Source/DSP/StepSequencer.cpp
    Source/DSP/Voice.cpp
    Source/DSP/SynthEngine.cpp
    Source/GUI/VoidLookAndFeel.cpp
    Source/GUI/Widgets.cpp
    Source/GUI/OscillatorPanel.cpp
    Source/GUI/FilterPanel.cpp
    Source/GUI/ModulationPanel.cpp
    Source/GUI/ModMatrixPanel.cpp
    Source/GUI/SequencerPanel.cpp
    Source/GUI/GlobalPanel.cpp)

target_include_directories(VoidSynth PRIVATE Source)

if (MSVC)
    target_compile_options(VoidSynth PRIVATE /W4 /permissive-)
else()
    target_compile_options(VoidSynth PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

target_compile_definitions(VoidSynth PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=1   # requires a JUCE licence to set to 0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_MODAL_LOOPS_PERMITTED=0)

target_link_libraries(VoidSynth PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
