# Kicker: kick drum synth. Built as part of the Neon Spectrum suite from the top-level CMakeLists.txt.

# VERSION is the single source of truth for Kicker's version (Semantic Versioning).
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" KICKER_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")

project(Kicker VERSION ${KICKER_VERSION} LANGUAGES C CXX)

juce_add_binary_data(KickerBinaryData
    SOURCES
        Resources/Fonts/RacingSansOne-Regular.ttf
)

# Identity: never change these. Ableton Live finds saved instances and user presets by them.
suite_add_plugin(Kicker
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
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS VST3 AU Standalone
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

target_link_libraries(Kicker
    PRIVATE
        KickerBinaryData
        suite_ui
        juce::juce_audio_utils
        juce::juce_dsp
)

add_executable(KickerRender Tools/RenderKick.cpp Source/dsp/KickVoice.cpp)
target_include_directories(KickerRender PRIVATE Source)

if(SUITE_BUILD_TESTS)
    add_subdirectory(Tests)

    # The CLI must accept every documented name and fail, without writing a file, on anything else.
    add_test(NAME KickerRender.accepts_hold COMMAND KickerRender "${CMAKE_CURRENT_BINARY_DIR}/render-test-hold.wav" hold=100 decay=300)
    add_test(NAME KickerRender.rejects_unknown_name COMMAND KickerRender "${CMAKE_CURRENT_BINARY_DIR}/render-test-bad.wav" hodl=100)
    set_tests_properties(KickerRender.rejects_unknown_name PROPERTIES WILL_FAIL TRUE)
endif()
