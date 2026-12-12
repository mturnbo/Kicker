cmake_minimum_required(VERSION 3.22)

project(Kicker VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_binary_data(KickerBinaryData
    SOURCES
        Resources/Fonts/RacingSansOne-Regular.ttf
)

juce_add_plugin(Kicker
    PRODUCT_NAME "Kicker"
    COMPANY_NAME "mturnbo"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    PLUGIN_MANUFACTURER_CODE Mtrn
    PLUGIN_CODE Kckr
    VST3_CATEGORIES Instrument Drum
    FORMATS VST3 Standalone
    COPY_PLUGIN_AFTER_BUILD TRUE
)

target_sources(Kicker
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PluginParameters.cpp
        Source/Presets.cpp
        Source/dsp/KickVoice.cpp
        Source/ui/KickerLookAndFeel.cpp
        Source/ui/Knob.cpp
        Source/ui/PlayPad.cpp
        Source/ui/WaveformDisplay.cpp
)

target_include_directories(Kicker PRIVATE Source)

target_compile_definitions(Kicker
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Kicker
    PRIVATE
        KickerBinaryData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

option(KICKER_BUILD_TESTS "Build unit tests" ON)

if(KICKER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(Tests)
endif()

add_executable(KickerRender Tools/RenderKick.cpp Source/dsp/KickVoice.cpp)
target_include_directories(KickerRender PRIVATE Source)
