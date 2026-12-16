# The suite_ui JUCE module plus its embedded fonts. The top-level CMakeLists.txt adds it once for every
# plug-in; a plug-in uses it with:
#   target_link_libraries(MyPlugin PRIVATE suite_ui)

juce_add_module("${CMAKE_CURRENT_SOURCE_DIR}")

juce_add_binary_data(SuiteUiFonts
    HEADER_NAME SuiteUiFonts.h
    NAMESPACE SuiteUiFonts
    SOURCES
        fonts/Inter-Regular.ttf
        fonts/Inter-Medium.ttf
        fonts/Inter-SemiBold.ttf
        fonts/Inter-Bold.ttf
        fonts/JetBrainsMono-Regular.ttf
        fonts/JetBrainsMono-Medium.ttf
)

target_link_libraries(suite_ui INTERFACE SuiteUiFonts)
