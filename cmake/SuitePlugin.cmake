# suite_add_plugin(<Target> <juce_add_plugin arguments...>)
#
# Wraps juce_add_plugin with the settings every Neon Spectrum plug-in shares, so a plug-in's own
# CMakeLists.txt only names its identity, formats and sources. Call it from plugins/<Name>/CMakeLists.txt
# after project(<Name> VERSION ...), which reads the plug-in's own VERSION file.
#
# It adds:
#   - VERSION from the plug-in's project() and COPY_PLUGIN_AFTER_BUILD from SUITE_COPY_PLUGINS
#   - the commit hash in one generated <Target>BuildInfo source (from the plug-in's Source/BuildInfo.cpp.in,
#     which receives @SUITE_GIT_COMMIT@), so a new commit doesn't change every compile command
#   - the shared JUCE defines and recommended config and warning flags
#   - ThinLTO with a link cache for Release builds
#
# Never pass a different PLUGIN_MANUFACTURER_CODE than Mtrn, and never change a released plug-in's
# PRODUCT_NAME, COMPANY_NAME or PLUGIN_CODE: hosts would see a new plug-in and lose saved instances.

function(suite_git_commit outVar)
    execute_process(
        COMMAND git rev-parse --short HEAD
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE commit
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
        RESULT_VARIABLE gitResult
    )
    if(NOT gitResult EQUAL 0 OR commit STREQUAL "")
        set(commit "unknown")
    endif()
    set(${outVar} "${commit}" PARENT_SCOPE)
endfunction()

function(suite_add_plugin target)
    juce_add_plugin(${target}
        VERSION ${PROJECT_VERSION}
        COPY_PLUGIN_AFTER_BUILD ${SUITE_COPY_PLUGINS}
        ${ARGN}
    )

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Source/BuildInfo.cpp.in")
        suite_git_commit(SUITE_GIT_COMMIT)
        configure_file(Source/BuildInfo.cpp.in "${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.cpp" @ONLY)
        target_sources(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.cpp")
    endif()

    target_compile_definitions(${target}
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
    )

    target_link_libraries(${target}
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    # Release builds use ThinLTO rather than JUCE's full LTO (juce_recommended_lto_flags). ThinLTO optimises
    # about as well, links in parallel, and keeps a cache of per-module results, so a rebuild only redoes the
    # modules that changed. Debug builds have no LTO.
    target_compile_options(${target} PUBLIC $<$<CONFIG:Release>:-flto=thin>)
    target_link_options(${target} PUBLIC
        $<$<CONFIG:Release>:-flto=thin>
        $<$<CONFIG:Release>:LINKER:-cache_path_lto,${SUITE_LTO_CACHE_DIR}>
        # Drop cache entries unused for a week, checked at most once an hour.
        $<$<CONFIG:Release>:LINKER:-prune_after_lto,604800>
        $<$<CONFIG:Release>:LINKER:-prune_interval_lto,3600>
        # Same workaround JUCE applies with its LTO flags (a linker bug in Xcode 15).
        $<$<CONFIG:Release>:LINKER:-weak_reference_mismatches,weak>
    )
endfunction()
