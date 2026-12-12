#include <catch2/catch_test_macros.hpp>

#include <juce_core/juce_core.h>

namespace
{
juce::File auBundle()
{
    return juce::File (KICKER_AU_BUNDLE);
}

// Returns the <dict> that follows <key>name</key> in a plist <dict>, or nullptr.
juce::XmlElement* valueForKey (juce::XmlElement& dict, const juce::String& name)
{
    for (auto* child = dict.getFirstChildElement(); child != nullptr; child = child->getNextElement())
        if (child->hasTagName ("key") && child->getAllSubText() == name)
            return child->getNextElement();
    return nullptr;
}

std::unique_ptr<juce::XmlElement> firstAudioComponent()
{
    const auto plist = juce::parseXML (auBundle().getChildFile ("Contents/Info.plist"));
    if (plist == nullptr)
        return nullptr;

    auto* root = plist->getChildByName ("dict");
    if (root == nullptr)
        return nullptr;

    auto* components = valueForKey (*root, "AudioComponents");
    if (components == nullptr || ! components->hasTagName ("array") || components->getFirstChildElement() == nullptr)
        return nullptr;

    return std::make_unique<juce::XmlElement> (*components->getFirstChildElement());
}

juce::String stringFor (juce::XmlElement& component, const juce::String& key)
{
    auto* value = valueForKey (component, key);
    return value != nullptr ? value->getAllSubText() : juce::String();
}
}

TEST_CASE ("AU component bundle is built")
{
    CHECK (auBundle().getFileName() == "Kicker.component");
    CHECK (auBundle().getChildFile ("Contents/MacOS/Kicker").existsAsFile());
}

TEST_CASE ("AU registers as an instrument with Kicker's codes")
{
    const auto component = firstAudioComponent();
    REQUIRE (component != nullptr);

    CHECK (stringFor (*component, "type") == "aumu");
    CHECK (stringFor (*component, "subtype") == "Kckr");
    CHECK (stringFor (*component, "manufacturer") == "Mtrn");
    CHECK (stringFor (*component, "name") == "mturnbo: Kicker");
}

TEST_CASE ("AU version matches the VERSION file")
{
    const auto component = firstAudioComponent();
    REQUIRE (component != nullptr);

    // AU encodes MAJOR.MINOR.PATCH as 0xMMMMmmpp.
    const auto parts = juce::StringArray::fromTokens (JucePlugin_VersionString, ".", "");
    REQUIRE (parts.size() == 3);
    const auto expected = (parts[0].getIntValue() << 16) | (parts[1].getIntValue() << 8) | parts[2].getIntValue();
    CHECK (stringFor (*component, "version").getIntValue() == expected);
}
