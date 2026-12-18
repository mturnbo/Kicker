# Rumbler: mono bass synth with three layers (Squelch, Body, Sub). Built as part of the Neon Spectrum suite
# from the top-level CMakeLists.txt.

# VERSION is the single source of truth for Rumbler's version (Semantic Versioning).
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" RUMBLER_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")

project(Rumbler VERSION ${RUMBLER_VERSION} LANGUAGES C CXX)

juce_add_binary_data(RumblerBinaryData
    SOURCES
        Resources/Fonts/RacingSansOne-Regular.ttf
)

# Identity: never change these once released. Ableton Live finds saved instances by them.
suite_add_plugin(Rumbler
    PRODUCT_NAME "Rumbler"
    COMPANY_NAME "mturnbo"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    PLUGIN_MANUFACTURER_CODE Mtrn
    PLUGIN_CODE Rmbl
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS VST3 AU Standalone
)

target_sources(Rumbler
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PluginParameters.cpp
        Source/dsp/Oscillator.cpp
        Source/dsp/Filters.cpp
        Source/dsp/Envelopes.cpp
        Source/dsp/MonoNoteTracker.cpp
        Source/dsp/Glide.cpp
        Source/dsp/Layers.cpp
        Source/dsp/RumblerEngine.cpp
        Source/dsp/Drive.cpp
        Source/dsp/Lfo.cpp
        Source/Presets.cpp
        Source/ui/Lane.cpp
        Source/ui/Controls.cpp
        Source/ui/OutputDisplay.cpp
)

target_include_directories(Rumbler PRIVATE Source)

target_link_libraries(Rumbler
    PRIVATE
        RumblerBinaryData
        suite_ui
        juce::juce_audio_utils
        juce::juce_dsp
)

if(SUITE_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
