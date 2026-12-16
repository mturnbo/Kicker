# Suite-level tests: the shared modules on their own.

# suite_ui on its own, with no Kicker sources or include paths: proves a future plug-in can use it unchanged.
juce_add_console_app(SuiteUiStandalone PRODUCT_NAME "SuiteUiStandalone" VERSION 1.0.0)
target_sources(SuiteUiStandalone PRIVATE SuiteUiStandalone.cpp)
target_compile_definitions(SuiteUiStandalone PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SuiteUiStandalone PRIVATE
    suite_ui
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)
add_test(NAME SuiteUi.builds_and_runs_standalone COMMAND SuiteUiStandalone)
