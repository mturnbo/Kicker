FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(Catch2)

add_executable(KickerTests
    KickVoiceTests.cpp
    PluginParameterTests.cpp
    PresetTests.cpp
    EditorTests.cpp
    VersionTests.cpp
)

# Link the plug-in's shared code (which already contains the compiled JUCE modules) and reuse its
# include paths and defines, rather than linking the JUCE modules again.
target_include_directories(KickerTests PRIVATE
    ${PROJECT_SOURCE_DIR}/Source
    $<TARGET_PROPERTY:Kicker,INCLUDE_DIRECTORIES>
)
target_compile_definitions(KickerTests PRIVATE
    $<TARGET_PROPERTY:Kicker,COMPILE_DEFINITIONS>
    KICKER_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)
target_link_libraries(KickerTests PRIVATE Kicker Catch2::Catch2WithMain)

include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(KickerTests)
