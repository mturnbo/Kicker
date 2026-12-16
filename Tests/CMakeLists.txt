FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG ${KICKER_CATCH2_TAG}
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(Catch2)

add_executable(KickerTests
    KickVoiceTests.cpp
    PluginParameterTests.cpp
    PresetTests.cpp
    EditorTests.cpp
    VersionTests.cpp
    AudioUnitBundleTests.cpp
    SpectrumTests.cpp
    UserPresetTests.cpp
    RenderArgsTests.cpp
    EngineReferenceTests.cpp
    reference/KickVoice_v0_10_0.cpp
)

# The AU bundle test reads the built component's Info.plist, so build the AU first.
add_dependencies(KickerTests Kicker_AU)

# Link the plug-in's shared code (which already contains the compiled JUCE modules) and reuse its
# include paths and defines, rather than linking the JUCE modules again.
target_include_directories(KickerTests PRIVATE
    ${PROJECT_SOURCE_DIR}/Source
    ${PROJECT_SOURCE_DIR}/Tools
    ${CMAKE_CURRENT_SOURCE_DIR}
    $<TARGET_PROPERTY:Kicker,INCLUDE_DIRECTORIES>
)
target_compile_definitions(KickerTests PRIVATE
    $<TARGET_PROPERTY:Kicker,COMPILE_DEFINITIONS>
    KICKER_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    KICKER_AU_BUNDLE="$<TARGET_BUNDLE_DIR:Kicker_AU>"
)
target_link_libraries(KickerTests PRIVATE Kicker Catch2::Catch2WithMain)

include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(KickerTests)
