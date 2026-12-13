cmake_minimum_required(VERSION 3.22)

# VERSION is the single source of truth for the version (Semantic Versioning).
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" KICKER_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")

project(Kicker VERSION ${KICKER_VERSION} LANGUAGES C CXX)

# Short commit hash, read at configure time; "unknown" outside a git checkout.
execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    OUTPUT_VARIABLE KICKER_GIT_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
    RESULT_VARIABLE gitResult
)
if(NOT gitResult EQUAL 0 OR KICKER_GIT_COMMIT STREQUAL "")
    set(KICKER_GIT_COMMIT "unknown")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

include(FetchContent)
include(cmake/Dependencies.cmake)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG ${KICKER_JUCE_TAG}
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

# CI turns this off: runners don't need the plug-in installed into ~/Library.
option(KICKER_COPY_PLUGIN "Copy the built plug-in into the user's plug-in folder" ON)

juce_add_binary_data(KickerBinaryData
    SOURCES
        Resources/Fonts/RacingSansOne-Regular.ttf
)

juce_add_plugin(Kicker
    PRODUCT_NAME "Kicker"
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "mturnbo"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    PLUGIN_MANUFACTURER_CODE Mtrn
    PLUGIN_CODE Kckr
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS VST3 AU Standalone
    COPY_PLUGIN_AFTER_BUILD ${KICKER_COPY_PLUGIN}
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
        Source/ui/PresetSelector.cpp
        Source/ui/Spectrum.cpp
        Source/ui/SpectrumDisplay.cpp
        Source/ui/WaveformDisplay.cpp
)

target_include_directories(Kicker PRIVATE Source)

# The commit hash lives in one generated file rather than a compile definition, so a new commit doesn't
# change every file's compile command (which would make ccache miss on everything).
configure_file(Source/BuildInfo.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.cpp" @ONLY)
target_sources(Kicker PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.cpp")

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
