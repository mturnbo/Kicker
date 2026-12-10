FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(Catch2)

add_executable(KickerTests
    KickVoiceTests.cpp
    ${PROJECT_SOURCE_DIR}/Source/dsp/KickVoice.cpp
)

target_include_directories(KickerTests PRIVATE ${PROJECT_SOURCE_DIR}/Source)
target_link_libraries(KickerTests PRIVATE Catch2::Catch2WithMain)

include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
catch_discover_tests(KickerTests)
