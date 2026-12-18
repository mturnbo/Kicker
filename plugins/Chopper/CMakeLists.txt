# Chopper: sample chopper. Built as part of the Neon Spectrum suite from the top-level CMakeLists.txt.

# VERSION is the single source of truth for Chopper's version (Semantic Versioning).
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" CHOPPER_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")

project(Chopper VERSION ${CHOPPER_VERSION} LANGUAGES C CXX)

juce_add_binary_data(ChopperBinaryData
    SOURCES
        Resources/Fonts/RacingSansOne-Regular.ttf
)

# Identity: never change these once released. Ableton Live finds saved instances by them.
suite_add_plugin(Chopper
    PRODUCT_NAME "Chopper"
    COMPANY_NAME "mturnbo"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    PLUGIN_MANUFACTURER_CODE Mtrn
    PLUGIN_CODE Chop
    VST3_CATEGORIES Instrument Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS VST3 AU Standalone
)

target_sources(Chopper
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Sample.cpp
        Source/Onsets.cpp
        Source/SamplePlayer.cpp
        Source/Pads.cpp
        Source/Presets.cpp
        Source/SliceEngine.cpp
        Source/ui/ChopperTheme.cpp
        Source/ui/SampleDisplay.cpp
        Source/ui/PadGrid.cpp
        Source/ui/PadSettingsPanel.cpp
)

target_include_directories(Chopper PRIVATE Source)

target_link_libraries(Chopper
    PRIVATE
        ChopperBinaryData
        suite_ui
        juce::juce_audio_utils
        juce::juce_dsp
)

if(SUITE_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
