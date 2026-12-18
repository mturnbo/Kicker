# Catch2 is fetched once for the whole suite in the top-level CMakeLists.txt.

add_executable(ChopperTests
    SampleTests.cpp
    StateTests.cpp
    PlaybackTests.cpp
    PadTests.cpp
    OnsetTests.cpp
    SliceTests.cpp
    PresetTests.cpp
    EditorTests.cpp
    VersionTests.cpp
)

# Link the plug-in's shared code (which already contains the compiled JUCE modules) and reuse its
# include paths and defines, rather than linking the JUCE modules again.
target_include_directories(ChopperTests PRIVATE
    ${PROJECT_SOURCE_DIR}/Source
    ${CMAKE_CURRENT_SOURCE_DIR}
    $<TARGET_PROPERTY:Chopper,INCLUDE_DIRECTORIES>
)
target_compile_definitions(ChopperTests PRIVATE
    $<TARGET_PROPERTY:Chopper,COMPILE_DEFINITIONS>
    CHOPPER_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(ChopperTests PRIVATE Chopper Catch2::Catch2WithMain)

catch_discover_tests(ChopperTests)
