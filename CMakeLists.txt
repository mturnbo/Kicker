cmake_minimum_required(VERSION 3.22)

# Neon Spectrum: one build for every plug-in in the suite. JUCE and Catch2 are fetched once here,
# the shared modules are added once, and each plug-in under plugins/ adds its own targets.
# Each plug-in keeps its own VERSION file and CHANGELOG; see cmake/SuitePlugin.cmake.
project(NeonSpectrum LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

# CI turns this off: runners don't need the plug-ins installed into ~/Library.
option(SUITE_COPY_PLUGINS "Copy built plug-ins into the user's plug-in folders" ON)
option(SUITE_BUILD_TESTS "Build unit tests" ON)
set(SUITE_LTO_CACHE_DIR "${CMAKE_BINARY_DIR}/lto-cache" CACHE PATH "ThinLTO link cache shared by all plug-ins")
# Build a subset locally, e.g. -DSUITE_PLUGINS=Kicker. Empty builds every folder under plugins/.
set(SUITE_PLUGINS "" CACHE STRING "Semicolon-separated plug-in folders to build (empty = all)")

include(FetchContent)
include(cmake/Dependencies.cmake)
include(cmake/SuitePlugin.cmake)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG ${SUITE_JUCE_TAG}
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

if(SUITE_BUILD_TESTS)
    enable_testing()
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG ${SUITE_CATCH2_TAG}
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(Catch2)
    include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
endif()

# Shared modules.
add_subdirectory(modules/suite_ui)

# Plug-ins.
if(SUITE_PLUGINS)
    set(suitePluginDirs ${SUITE_PLUGINS})
else()
    file(GLOB suitePluginDirs RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/plugins" "${CMAKE_CURRENT_SOURCE_DIR}/plugins/*")
endif()
foreach(pluginDir IN LISTS suitePluginDirs)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/plugins/${pluginDir}/CMakeLists.txt")
        add_subdirectory(plugins/${pluginDir})
    endif()
endforeach()

# Suite-level tests (shared modules on their own).
if(SUITE_BUILD_TESTS)
    add_subdirectory(tests)
endif()
