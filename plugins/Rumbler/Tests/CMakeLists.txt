# Catch2 is fetched once for the whole suite in the top-level CMakeLists.txt.

add_executable(RumblerTests
    DspTests.cpp
    VoiceTests.cpp
    EngineTests.cpp
    PluginTests.cpp
    VersionTests.cpp
    ModulationTests.cpp
    PresetTests.cpp
)

# Link the plug-in's shared code (which already contains the compiled JUCE modules) and reuse its
# include paths and defines, rather than linking the JUCE modules again.
target_include_directories(RumblerTests PRIVATE
    ${PROJECT_SOURCE_DIR}/Source
    ${CMAKE_CURRENT_SOURCE_DIR}
    $<TARGET_PROPERTY:Rumbler,INCLUDE_DIRECTORIES>
)
target_compile_definitions(RumblerTests PRIVATE
    $<TARGET_PROPERTY:Rumbler,COMPILE_DEFINITIONS>
    RUMBLER_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(RumblerTests PRIVATE Rumbler Catch2::Catch2WithMain)

catch_discover_tests(RumblerTests)
