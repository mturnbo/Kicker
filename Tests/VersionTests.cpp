#include <catch2/catch_test_macros.hpp>

#include <juce_core/juce_core.h>

#include "BuildInfo.h"

namespace
{
juce::String versionFileContents()
{
    return juce::File (KICKER_SOURCE_DIR).getChildFile ("VERSION").loadFileAsString().trim();
}
}

TEST_CASE ("Compiled-in version matches the VERSION file")
{
    const auto fileVersion = versionFileContents();
    REQUIRE (fileVersion.isNotEmpty());
    CHECK (juce::String (JucePlugin_VersionString) == fileVersion);
}

TEST_CASE ("VERSION is MAJOR.MINOR.PATCH")
{
    const auto parts = juce::StringArray::fromTokens (versionFileContents(), ".", "");
    REQUIRE (parts.size() == 3);
    for (const auto& part : parts)
        CHECK (part.containsOnly ("0123456789"));
}

TEST_CASE ("CHANGELOG has an entry for the current version")
{
    const auto changelog = juce::File (KICKER_SOURCE_DIR).getChildFile ("CHANGELOG.md").loadFileAsString();
    CHECK (changelog.contains ("## [" + versionFileContents() + "]"));
}

TEST_CASE ("Git commit is baked in")
{
    const juce::String commit (kicker::gitCommit);
    CAPTURE (commit);
    const bool isShortHash = commit.length() >= 7 && commit.containsOnly ("0123456789abcdef");
    CHECK ((isShortHash || commit == "unknown"));
}
