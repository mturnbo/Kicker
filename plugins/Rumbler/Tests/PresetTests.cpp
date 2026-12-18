#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "PluginEditor.h"
#include "PluginProcessor.h"

using Catch::Matchers::WithinAbs;
namespace ids = rumbler::paramIds;

namespace
{
struct TemporaryFolder
{
    juce::File directory = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("RumblerPresetTest", "", false);
    TemporaryFolder() { directory.createDirectory(); }
    ~TemporaryFolder() { directory.deleteRecursively(); }
};

// A processor whose presets live in a temporary folder.
struct PresetFixture
{
    juce::ScopedJuceInitialiser_GUI gui;
    TemporaryFolder folder;
    RumblerAudioProcessor processor;

    PresetFixture() { processor.presets.setDirectory (folder.directory); }

    void set (const juce::String& id, float plain)
    {
        auto* parameter = processor.state.getParameter (id);
        REQUIRE (parameter != nullptr);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (plain));
    }

    float get (const juce::String& id) const
    {
        auto* parameter = processor.state.getParameter (id);
        return parameter->convertFrom0to1 (parameter->getValue());
    }
};

struct MenuItemState
{
    bool found = false;
    bool enabled = false;
    bool ticked = false;
};

MenuItemState menuItem (const juce::PopupMenu& menu, int itemId)
{
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        if (it.getItem().itemID == itemId)
            return { true, it.getItem().isEnabled, it.getItem().isTicked };
    return {};
}
}

TEST_CASE ("Presets live in ~/Library/Audio/Presets/mturnbo/Rumbler by default")
{
    const auto expected = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/mturnbo/Rumbler");
    CHECK (rumbler::PresetLibrary::defaultDirectory() == expected);
    CHECK (juce::String (rumbler::PresetLibrary::fileExtension) == ".rumblerpreset");
}

TEST_CASE ("A preset round trip brings back every parameter, the new ones included")
{
    PresetFixture f;
    f.set (ids::sqCutoff, 900.0f);
    f.set (ids::bdFilterType, 2.0f);
    f.set (ids::subOctave, 0.0f);
    f.set (ids::driveAmount, 70.0f);
    f.set (ids::driveSubThru, 1.0f);
    f.set (ids::lfoWave, 4.0f);
    f.set (ids::lfoSync, 1.0f);
    f.set (ids::lfoDivision, 5.0f);
    f.set (ids::lfoDepth, 40.0f);
    f.set (ids::lfoTarget, 2.0f);
    f.set (ids::modWheelTarget, 1.0f);
    REQUIRE (f.processor.savePreset ("Rubber Line", false).wasOk());
    CHECK (f.processor.presets.fileFor ("Rubber Line").existsAsFile());
    CHECK (f.processor.getPresetName() == "Rubber Line");
    CHECK_FALSE (f.processor.isPresetModified());

    std::vector<float> saved;
    for (auto* parameter : f.processor.getParameters())
        saved.push_back (parameter->getValue());

    f.processor.initialise();
    CHECK (f.processor.getPresetName().isEmpty());
    CHECK_THAT (f.get (ids::driveAmount), WithinAbs (25.0, 0.01));

    REQUIRE (f.processor.loadPreset (f.processor.presets.indexOf ("Rubber Line")).wasOk());
    CHECK (f.processor.getPresetName() == "Rubber Line");
    CHECK_FALSE (f.processor.isPresetModified());
    const auto& parameters = f.processor.getParameters();
    for (size_t i = 0; i < saved.size(); ++i)
        CHECK_THAT (parameters[static_cast<int> (i)]->getValue(), WithinAbs (saved[i], 1.0e-6));
}

TEST_CASE ("The modified mark follows any parameter change, and Save clears it")
{
    PresetFixture f;
    REQUIRE (f.processor.savePreset ("Pad", false).wasOk());
    CHECK_FALSE (f.processor.isPresetModified());
    f.set (ids::lfoRate, 7.0f);
    CHECK (f.processor.isPresetModified());
    REQUIRE (f.processor.savePreset ("Pad", true).wasOk());
    CHECK_FALSE (f.processor.isPresetModified());
}

TEST_CASE ("A preset that doesn't mention a parameter loads it at its default")
{
    PresetFixture f;
    f.set (ids::driveTone, 1000.0f);
    REQUIRE (f.processor.savePreset ("Old", false).wasOk());

    // Take Drive Tone out of the file, as a preset from an earlier version would be.
    const auto file = f.processor.presets.fileFor ("Old");
    auto xml = juce::parseXML (file);
    REQUIRE (xml != nullptr);
    auto* stateXml = xml->getChildElement (0);
    for (auto* child : stateXml->getChildIterator())
    {
        if (child->getStringAttribute ("id") == ids::driveTone)
        {
            stateXml->removeChildElement (child, true);
            break;
        }
    }
    REQUIRE (xml->writeTo (file));

    f.set (ids::driveTone, 2000.0f);
    REQUIRE (f.processor.loadPresetFile (file).wasOk());
    CHECK_THAT (f.get (ids::driveTone), WithinAbs (rumbler::DriveParams {}.toneHz, 1.0));
}

TEST_CASE ("A damaged, foreign or missing preset file is refused and changes nothing")
{
    PresetFixture f;
    f.set (ids::sqCutoff, 777.0f);
    const auto before = f.get (ids::sqCutoff);

    const auto damaged = f.folder.directory.getChildFile ("Damaged.rumblerpreset");
    damaged.replaceWithText ("<RumblerPreset formatVersion=\"1\"><Rumbl");
    CHECK (f.processor.loadPresetFile (damaged).failed());

    const auto foreign = f.folder.directory.getChildFile ("Foreign.rumblerpreset");
    foreign.replaceWithText ("<ChopperPreset formatVersion=\"1\"><RumblerState/></ChopperPreset>");
    CHECK (f.processor.loadPresetFile (foreign).failed());

    const auto newer = f.folder.directory.getChildFile ("Newer.rumblerpreset");
    newer.replaceWithText ("<RumblerPreset formatVersion=\"99\"><RumblerState/></RumblerPreset>");
    const auto result = f.processor.loadPresetFile (newer);
    CHECK (result.failed());
    CHECK (result.getErrorMessage().contains ("newer"));

    CHECK (f.processor.loadPresetFile (f.folder.directory.getChildFile ("Gone.rumblerpreset")).failed());

    CHECK_THAT (f.get (ids::sqCutoff), WithinAbs (before, 0.01));
    CHECK (f.processor.getPresetName().isEmpty());
}

TEST_CASE ("Names are trimmed and checked; Init is reserved")
{
    juce::String trimmed;
    CHECK (rumbler::PresetLibrary::validateName ("  Acid Line  ", trimmed).wasOk());
    CHECK (trimmed == "Acid Line");
    CHECK (rumbler::PresetLibrary::validateName ("", trimmed).failed());
    CHECK (rumbler::PresetLibrary::validateName ("a/b", trimmed).failed());
    CHECK (rumbler::PresetLibrary::validateName (".hidden", trimmed).failed());
    CHECK (rumbler::PresetLibrary::validateName ("init", trimmed).failed());
    CHECK (rumbler::PresetLibrary::validateName (juce::String::repeatedString ("x", 65), trimmed).failed());
}

TEST_CASE ("The arrows step through presets by name and wrap")
{
    PresetFixture f;
    for (const auto* name : { "B", "A", "C" })
    {
        f.set (ids::glide, static_cast<float> (name[0] - 'A') * 100.0f + 10.0f);
        REQUIRE (f.processor.savePreset (name, false).wasOk());
    }
    f.processor.initialise();
    f.processor.nextPreset();
    CHECK (f.processor.getPresetName() == "A");
    CHECK_THAT (f.get (ids::glide), WithinAbs (10.0, 0.5));
    f.processor.nextPreset();
    f.processor.nextPreset();
    CHECK (f.processor.getPresetName() == "C");
    f.processor.nextPreset();
    CHECK (f.processor.getPresetName() == "A");
    f.processor.previousPreset();
    CHECK (f.processor.getPresetName() == "C");
}

TEST_CASE ("Rename keeps the preset current; Delete keeps the sound and shows it modified")
{
    PresetFixture f;
    f.set (ids::sqResonance, 90.0f);
    REQUIRE (f.processor.savePreset ("First", false).wasOk());
    REQUIRE (f.processor.renameCurrentPreset ("Second").wasOk());
    CHECK (f.processor.getPresetName() == "Second");
    CHECK_FALSE (f.processor.presets.fileFor ("First").existsAsFile());
    CHECK_FALSE (f.processor.isPresetModified());

    REQUIRE (f.processor.deleteCurrentPreset().wasOk());
    CHECK_FALSE (f.processor.presets.fileFor ("Second").existsAsFile());
    CHECK (f.processor.getPresetName() == "Second");
    CHECK (f.processor.isPresetModified());
    CHECK_THAT (f.get (ids::sqResonance), WithinAbs (90.0, 0.01));
}

TEST_CASE ("A Set reopens on its preset's name, unmodified")
{
    PresetFixture f;
    f.set (ids::lfoDepth, 55.0f);
    REQUIRE (f.processor.savePreset ("Set Sound", false).wasOk());
    juce::MemoryBlock session;
    f.processor.getStateInformation (session);

    RumblerAudioProcessor reopened;
    reopened.presets.setDirectory (f.folder.directory);
    reopened.setStateInformation (session.getData(), static_cast<int> (session.getSize()));
    CHECK (reopened.getPresetName() == "Set Sound");
    CHECK_FALSE (reopened.isPresetModified());
    auto* depth = reopened.state.getParameter (ids::lfoDepth);
    CHECK_THAT (depth->convertFrom0to1 (depth->getValue()), WithinAbs (55.0, 0.01));
}

TEST_CASE ("The preset pill shows the preset, and its menu saves, loads, renames and inits")
{
    PresetFixture f;
    std::unique_ptr<RumblerAudioProcessorEditor> editor (dynamic_cast<RumblerAudioProcessorEditor*> (f.processor.createEditor()));
    REQUIRE (editor != nullptr);
    auto& pill = editor->getHeader().getPresetPill();
    CHECK (pill.isVisible());
    CHECK (pill.getDisplayedText() == "Init");

    auto menu = editor->buildPresetMenu();
    CHECK_FALSE (menuItem (menu, RumblerAudioProcessorEditor::saveItem).enabled);
    CHECK (menuItem (menu, RumblerAudioProcessorEditor::saveAsItem).enabled);

    f.set (ids::sqDecay, 900.0f);
    editor->finishSaveAs ("Menu Sound");
    CHECK (f.processor.getPresetName() == "Menu Sound");
    CHECK (pill.getDisplayedText() == "Menu Sound");

    f.set (ids::sqDecay, 100.0f);
    editor->syncPresetPill();
    CHECK (pill.getDisplayedText().contains ("*"));

    menu = editor->buildPresetMenu();
    CHECK (menuItem (menu, 1).ticked);
    CHECK (menuItem (menu, RumblerAudioProcessorEditor::saveItem).enabled);
    editor->handlePresetMenuResult (1); // load it back
    CHECK_THAT (f.get (ids::sqDecay), WithinAbs (900.0, 0.5));
    CHECK (pill.getDisplayedText() == "Menu Sound");

    editor->finishRename ("Renamed");
    CHECK (pill.getDisplayedText() == "Renamed");

    editor->handlePresetMenuResult (RumblerAudioProcessorEditor::initItem);
    CHECK (pill.getDisplayedText() == "Init");
    CHECK_THAT (f.get (ids::sqDecay), WithinAbs (rumbler::SquelchParams {}.decayMs, 0.5));

    // A name that isn't allowed reopens the dialog with the reason instead of saving.
    editor->finishSaveAs ("bad/name");
    REQUIRE (editor->getActiveDialog() != nullptr);
    CHECK (f.processor.getPresetName().isEmpty());
}
