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

# Shared UI for the plug-in suite (theme, fonts, components); see modules/suite_ui.
add_subdirectory(modules/suite_ui)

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
        Source/ui/KickerTheme.cpp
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
        suite_ui
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# Release builds use ThinLTO rather than JUCE's full LTO (juce_recommended_lto_flags). ThinLTO optimises
# about as well, links in parallel, and keeps a cache of per-module results, so a rebuild only redoes the
# modules that changed. Debug builds have no LTO.
set(KICKER_LTO_CACHE_DIR "${CMAKE_BINARY_DIR}/lto-cache" CACHE PATH "ThinLTO link cache")
target_compile_options(Kicker PUBLIC $<$<CONFIG:Release>:-flto=thin>)
target_link_options(Kicker PUBLIC
    $<$<CONFIG:Release>:-flto=thin>
    $<$<CONFIG:Release>:LINKER:-cache_path_lto,${KICKER_LTO_CACHE_DIR}>
    # Drop cache entries unused for a week, checked at most once an hour.
    $<$<CONFIG:Release>:LINKER:-prune_after_lto,604800>
    $<$<CONFIG:Release>:LINKER:-prune_interval_lto,3600>
    # Same workaround JUCE applies with its LTO flags (a linker bug in Xcode 15).
    $<$<CONFIG:Release>:LINKER:-weak_reference_mismatches,weak>
)

option(KICKER_BUILD_TESTS "Build unit tests" ON)

if(KICKER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(Tests)
endif()

add_executable(KickerRender Tools/RenderKick.cpp Source/dsp/KickVoice.cpp)
target_include_directories(KickerRender PRIVATE Source)

if(KICKER_BUILD_TESTS)
    # The CLI must accept every documented name and fail, without writing a file, on anything else.
    add_test(NAME KickerRender.accepts_hold COMMAND KickerRender "${CMAKE_BINARY_DIR}/render-test-hold.wav" hold=100 decay=300)
    add_test(NAME KickerRender.rejects_unknown_name COMMAND KickerRender "${CMAKE_BINARY_DIR}/render-test-bad.wav" hodl=100)
    set_tests_properties(KickerRender.rejects_unknown_name PROPERTIES WILL_FAIL TRUE)
endif()
