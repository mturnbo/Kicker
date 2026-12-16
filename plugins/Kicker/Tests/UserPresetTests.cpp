#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

namespace
{
using Catch::Matchers::WithinAbs;
namespace ids = kicker::paramIds;

struct Fixture
{
    juce::ScopedJuceInitialiser_GUI juce;
    testing::TemporaryPresetFolder folder;
    KickerAudioProcessor processor;
    bool usesTemporaryPresets = (processor.presets.setUserDirectory (folder.directory), true);
    kicker::PresetManager& presets = processor.presets;

    float value (const char* id) { return processor.state.getRawParameterValue (id)->load(); }

    void set (const char* id, float plain)
    {
        auto* parameter = processor.state.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (plain));
    }

    juce::File fileFor (const juce::String& name) const
    {
        return folder.directory.getChildFile (name + kicker::PresetManager::fileExtension);
    }

    void writeFile (const juce::String& fileName, const juce::String& contents) const
    {
        folder.directory.createDirectory();
        folder.directory.getChildFile (fileName).replaceWithText (contents);
    }
};

float storedValue (const juce::File& file, const juce::String& id)
{
    const auto xml = juce::parseXML (file);
    REQUIRE (xml != nullptr);
    for (const auto* parameter : xml->getChildWithTagNameIterator ("PARAM"))
        if (parameter->getStringAttribute ("id") == id)
            return static_cast<float> (parameter->getDoubleAttribute ("value"));
    FAIL ("No value for " << id);
    return 0.0f;
}
}

TEST_CASE ("Save As writes a preset file that a new session loads back exactly")
{
    Fixture f;
    f.set (ids::tune, 47.0f);
    f.set (ids::decay, 640.0f);
    f.set (ids::driveMode, 2.0f);

    REQUIRE (f.presets.saveAs ("Deep One", false).wasOk());

    const auto file = f.fileFor ("Deep One");
    REQUIRE (file.existsAsFile());
    const auto xml = juce::parseXML (file);
    REQUIRE (xml != nullptr);
    CHECK (xml->hasTagName ("KickerPreset"));
    CHECK (xml->getIntAttribute ("formatVersion") == 1);
    CHECK (xml->getStringAttribute ("pluginVersion") == JucePlugin_VersionString);
    CHECK (xml->getNumChildElements() == static_cast<int> (f.processor.getParameters().size()));
    CHECK_THAT (storedValue (file, ids::tune), WithinAbs (47.0, 1.0e-3));
    CHECK_THAT (storedValue (file, ids::decay), WithinAbs (640.0, 1.0e-3));

    CHECK (f.presets.currentName() == "Deep One");
    CHECK (f.presets.currentIsUser());
    CHECK_FALSE (f.presets.isDirty());

    // A fresh processor pointed at the same folder lists it after the factory presets and loads the same sound.
    KickerAudioProcessor other;
    other.presets.setUserDirectory (f.folder.directory);
    REQUIRE (other.presets.numPresets() == other.presets.numFactoryPresets() + 1);
    const int index = other.presets.numFactoryPresets();
    CHECK (other.presets.names()[index] == "Deep One");
    CHECK (other.presets.isUserPreset (index));
    other.presets.load (index);
    for (auto* parameter : f.processor.getParameters())
    {
        const auto id = dynamic_cast<juce::RangedAudioParameter*> (parameter)->getParameterID();
        CAPTURE (id);
        CHECK_THAT (other.state.getRawParameterValue (id)->load(), WithinAbs (f.value (id.toRawUTF8()), 1.0e-3));
    }
}

TEST_CASE ("Names are trimmed and checked")
{
    juce::String trimmed;
    CHECK (kicker::PresetManager::validateName ("  Big Kick  ", trimmed).wasOk());
    CHECK (trimmed == "Big Kick");
    CHECK (kicker::PresetManager::validateName (juce::String::repeatedString ("a", 64), trimmed).wasOk());

    for (const auto* bad : { "", "   ", "a/b", "a\\b", "a:b", ".hidden", "Init", "init", "  808 LONG " })
    {
        CAPTURE (bad);
        CHECK (kicker::PresetManager::validateName (bad, trimmed).failed());
    }
    CHECK (kicker::PresetManager::validateName (juce::String::repeatedString ("a", 65), trimmed).failed());

    Fixture f;
    CHECK (f.presets.saveAs ("Hard Clip", false).failed());
    CHECK (f.presets.saveAs ("a/b", true).failed());
    REQUIRE (f.presets.saveAs ("  Spaced  ", false).wasOk());
    CHECK (f.fileFor ("Spaced").existsAsFile());
    CHECK (f.presets.currentName() == "Spaced");
}

TEST_CASE ("Saving over an existing user preset needs overwrite, whatever the case")
{
    Fixture f;
    f.set (ids::tune, 50.0f);
    REQUIRE (f.presets.saveAs ("Kick", false).wasOk());

    f.set (ids::tune, 60.0f);
    CHECK (f.presets.userPresetExists ("kick"));
    CHECK (f.presets.saveAs ("KICK", false).failed());
    CHECK_THAT (storedValue (f.fileFor ("Kick"), ids::tune), WithinAbs (50.0, 1.0e-3));

    REQUIRE (f.presets.saveAs ("KICK", true).wasOk());
    REQUIRE (f.presets.numPresets() == f.presets.numFactoryPresets() + 1);
    CHECK (f.presets.names()[f.presets.numFactoryPresets()] == "KICK");
    CHECK_THAT (storedValue (f.fileFor ("KICK"), ids::tune), WithinAbs (60.0, 1.0e-3));
}

TEST_CASE ("Rename moves the file and keeps the preset current")
{
    Fixture f;
    REQUIRE (f.presets.saveAs ("Alpha", false).wasOk());
    REQUIRE (f.presets.saveAs ("Beta", false).wasOk());
    f.presets.load (f.presets.numFactoryPresets()); // Alpha

    REQUIRE (f.presets.rename ("Alpha", "Gamma").wasOk());
    CHECK_FALSE (f.fileFor ("Alpha").existsAsFile());
    CHECK (f.fileFor ("Gamma").existsAsFile());
    CHECK (f.presets.currentName() == "Gamma");
    CHECK (f.presets.isUserPreset (f.presets.currentIndex()));
    CHECK_FALSE (f.presets.isDirty());

    // A case-only rename really changes the file's name.
    REQUIRE (f.presets.rename ("Gamma", "gamma").wasOk());
    CHECK (f.folder.directory.findChildFiles (juce::File::findFiles, false, "*.kickerpreset").size() == 2);
    CHECK (f.presets.currentName() == "gamma");
    CHECK (f.presets.names().contains ("gamma", false));
    bool foundLowerCase = false;
    for (const auto& file : f.folder.directory.findChildFiles (juce::File::findFiles, false, "*.kickerpreset"))
        foundLowerCase = foundLowerCase || file.getFileName() == "gamma.kickerpreset";
    CHECK (foundLowerCase);

    CHECK (f.presets.rename ("gamma", "Beta").failed());     // taken by another user preset
    CHECK (f.presets.rename ("gamma", "909 Punch").failed()); // factory name
    CHECK (f.presets.rename ("gamma", "a:b").failed());
    CHECK (f.presets.rename ("Missing", "Whatever").failed());
    CHECK (f.presets.currentName() == "gamma");

    // Renaming a preset that isn't current leaves the current one alone.
    REQUIRE (f.presets.rename ("Beta", "Delta").wasOk());
    CHECK (f.presets.currentName() == "gamma");
}

TEST_CASE ("Delete removes the file and keeps the sound")
{
    Fixture f;
    f.set (ids::tune, 44.0f);
    REQUIRE (f.presets.saveAs ("Gone Soon", false).wasOk());

    REQUIRE (f.presets.remove ("Gone Soon").wasOk());
    CHECK_FALSE (f.fileFor ("Gone Soon").exists());
    CHECK (f.presets.numPresets() == f.presets.numFactoryPresets());
    CHECK (f.presets.currentIndex() == -1);
    CHECK (f.presets.currentName() == "Gone Soon");
    CHECK (f.presets.isDirty());
    CHECK_THAT (f.value (ids::tune), WithinAbs (44.0, 1.0e-3));
    CHECK (f.processor.getCurrentProgram() == 0);

    CHECK (f.presets.remove ("Gone Soon").failed());

    // The arrows still work from a missing preset.
    f.presets.next();
    CHECK (f.presets.currentIndex() == 0);
}

TEST_CASE ("Unreadable or unexpected files are skipped; missing and unknown values are handled")
{
    Fixture f;
    f.writeFile ("Broken.kickerpreset", "<KickerPreset formatVersion=\"1\"><PARAM id=\"tune\"");
    f.writeFile ("Wrong Root.kickerpreset", "<Something/>");
    f.writeFile ("Init.kickerpreset", "<KickerPreset formatVersion=\"1\"/>"); // clashes with a factory name
    f.writeFile ("Notes.txt", "not a preset");
    f.writeFile ("Partial.kickerpreset",
                 "<KickerPreset formatVersion=\"1\">"
                 "<PARAM id=\"tune\" value=\"62\"/>"
                 "<PARAM id=\"decay\" value=\"99999\"/>"
                 "<PARAM id=\"fromTheFuture\" value=\"1\"/>"
                 "</KickerPreset>");

    f.presets.rescan();
    REQUIRE (f.presets.numPresets() == f.presets.numFactoryPresets() + 1);
    CHECK (f.presets.names()[f.presets.numFactoryPresets()] == "Partial");

    f.set (ids::drive, 90.0f);
    f.presets.load (f.presets.numFactoryPresets());
    CHECK_THAT (f.value (ids::tune), WithinAbs (62.0, 1.0e-3));
    CHECK_THAT (f.value (ids::decay), WithinAbs (1500.0, 1.0e-3)); // clamped to the range
    CHECK_THAT (f.value (ids::drive), WithinAbs (30.0, 1.0e-3));   // not in the file: default
}

TEST_CASE ("A preset file saved before Hold and Tail existed loads with them off")
{
    Fixture f;
    f.writeFile ("Old Kick.kickerpreset",
                 "<KickerPreset formatVersion=\"1\" pluginVersion=\"0.10.0\">"
                 "<PARAM id=\"tune\" value=\"50\"/>"
                 "<PARAM id=\"decay\" value=\"400\"/>"
                 "</KickerPreset>");
    f.presets.rescan();
    REQUIRE (f.presets.numPresets() == f.presets.numFactoryPresets() + 1);

    f.set (ids::hold, 150.0f);
    f.set (ids::tailLevel, 30.0f);
    f.set (ids::tailDecay, 2000.0f);
    f.presets.load (f.presets.numFactoryPresets());
    CHECK_THAT (f.value (ids::hold), WithinAbs (0.0, 0.0));
    CHECK_THAT (f.value (ids::tailLevel), WithinAbs (0.0, 0.0));
    CHECK_THAT (f.value (ids::tailDecay), WithinAbs (600.0, 1.0e-2));
    CHECK_THAT (f.value (ids::decay), WithinAbs (400.0, 1.0e-2));
    CHECK_FALSE (f.presets.isDirty());
}

TEST_CASE ("Save As stores Hold and the tail and loads them back")
{
    Fixture f;
    f.set (ids::hold, 60.0f);
    f.set (ids::tailLevel, 8.0f);
    f.set (ids::tailDecay, 1400.0f);
    REQUIRE (f.presets.saveAs ("Held", false));
    CHECK_THAT (storedValue (f.fileFor ("Held"), ids::hold), WithinAbs (60.0, 1.0e-2));
    CHECK_THAT (storedValue (f.fileFor ("Held"), ids::tailLevel), WithinAbs (8.0, 1.0e-2));
    CHECK_THAT (storedValue (f.fileFor ("Held"), ids::tailDecay), WithinAbs (1400.0, 1.0e-1));

    f.set (ids::hold, 0.0f);
    f.set (ids::tailLevel, 0.0f);
    f.set (ids::tailDecay, 600.0f);
    f.presets.load (f.presets.currentIndex());
    CHECK_THAT (f.value (ids::hold), WithinAbs (60.0, 1.0e-2));
    CHECK_THAT (f.value (ids::tailLevel), WithinAbs (8.0, 1.0e-2));
    CHECK_THAT (f.value (ids::tailDecay), WithinAbs (1400.0, 1.0e-1));
}

TEST_CASE ("Modified flag follows parameter changes, loads and saves")
{
    Fixture f;
    f.presets.load (2);
    CHECK_FALSE (f.presets.isDirty());

    f.set (ids::decay, 500.0f);
    CHECK (f.presets.isDirty());
    f.set (ids::decay, 380.0f); // back to 909 Punch's value
    CHECK_FALSE (f.presets.isDirty());

    f.set (ids::clickTone, 7000.0f);
    CHECK (f.presets.isDirty());
    REQUIRE (f.presets.saveAs ("Punchier", false).wasOk());
    CHECK_FALSE (f.presets.isDirty());

    f.set (ids::level, -3.0f);
    CHECK (f.presets.isDirty());
    f.presets.load (f.presets.currentIndex());
    CHECK_FALSE (f.presets.isDirty());
    CHECK_THAT (f.value (ids::level), WithinAbs (0.0, 1.0e-3));
}

TEST_CASE ("Arrows step through factory presets, then user presets by name, and wrap")
{
    Fixture f;
    REQUIRE (f.presets.saveAs ("Zed", false).wasOk());
    REQUIRE (f.presets.saveAs ("Kick 10", false).wasOk());
    REQUIRE (f.presets.saveAs ("Kick 9", false).wasOk());

    const auto names = f.presets.names();
    const int factory = f.presets.numFactoryPresets();
    REQUIRE (names.size() == factory + 3);
    CHECK (names[factory] == "Kick 9");
    CHECK (names[factory + 1] == "Kick 10");
    CHECK (names[factory + 2] == "Zed");

    f.presets.load (factory - 1); // last factory preset
    f.presets.next();
    CHECK (f.presets.currentName() == "Kick 9");
    f.presets.load (factory + 2);
    f.presets.next();
    CHECK (f.presets.currentIndex() == 0);
    f.presets.previous();
    CHECK (f.presets.currentName() == "Zed");
}

TEST_CASE ("Host programs stay factory-only")
{
    Fixture f;
    REQUIRE (f.presets.saveAs ("Mine", false).wasOk());

    CHECK (f.processor.getNumPrograms() == f.presets.numFactoryPresets());
    CHECK (f.processor.getCurrentProgram() == 0); // a user preset is current
    CHECK (f.processor.getProgramName (f.presets.numFactoryPresets()).isEmpty());

    f.processor.setCurrentProgram (f.presets.numFactoryPresets()); // out of range: ignored
    CHECK (f.presets.currentName() == "Mine");
    f.processor.setCurrentProgram (4);
    CHECK (f.presets.currentName() == "Hard Clip");
}

TEST_CASE ("A session reopens on its user preset, or keeps its sound if the preset is gone")
{
    Fixture f;
    f.set (ids::tune, 52.0f);
    REQUIRE (f.presets.saveAs ("Session Kick", false).wasOk());
    f.set (ids::sweep, 20.0f); // modified after saving

    juce::MemoryBlock saved;
    f.processor.getStateInformation (saved);

    {
        KickerAudioProcessor restored;
        restored.presets.setUserDirectory (f.folder.directory);
        restored.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
        CHECK (restored.presets.currentName() == "Session Kick");
        CHECK (restored.presets.isUserPreset (restored.presets.currentIndex()));
        CHECK (restored.presets.isDirty());
        CHECK_THAT (restored.state.getRawParameterValue (ids::sweep)->load(), WithinAbs (20.0, 1.0e-3));
    }

    REQUIRE (f.presets.remove ("Session Kick").wasOk());

    KickerAudioProcessor restored;
    restored.presets.setUserDirectory (f.folder.directory);
    restored.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    CHECK (restored.presets.currentName() == "Session Kick");
    CHECK (restored.presets.currentIndex() == -1);
    CHECK (restored.presets.isDirty());
    CHECK_THAT (restored.state.getRawParameterValue (ids::tune)->load(), WithinAbs (52.0, 1.0e-3));
    CHECK_THAT (restored.state.getRawParameterValue (ids::sweep)->load(), WithinAbs (20.0, 1.0e-3));
}

TEST_CASE ("Presets save to the Kicker folder under ~/Library/Audio/Presets by default")
{
    const auto folder = kicker::PresetManager::defaultUserDirectory();
    CHECK (folder.getFullPathName().endsWith ("/Library/Audio/Presets/mturnbo/Kicker"));
    CHECK (folder.isAChildOf (juce::File::getSpecialLocation (juce::File::userHomeDirectory)));
}

namespace
{
struct EditorFixture : Fixture
{
    std::unique_ptr<KickerAudioProcessorEditor> editor {
        dynamic_cast<KickerAudioProcessorEditor*> (processor.createEditor())
    };
};

struct MenuItemState
{
    bool found = false;
    bool enabled = false;
};

MenuItemState menuItem (const juce::PopupMenu& menu, int itemId)
{
    for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        if (it.getItem().itemID == itemId)
            return { true, it.getItem().isEnabled };
    return {};
}
}

TEST_CASE ("Preset menu lists factory and user presets with Save As, Rename and Delete")
{
    EditorFixture f;
    auto menu = f.editor->buildPresetMenu();
    CHECK (menuItem (menu, 1).found);
    CHECK (menuItem (menu, KickerAudioProcessorEditor::saveAsItem).enabled);
    CHECK_FALSE (menuItem (menu, KickerAudioProcessorEditor::renameItem).enabled); // factory preset loaded
    CHECK_FALSE (menuItem (menu, KickerAudioProcessorEditor::deleteItem).enabled);

    REQUIRE (f.presets.saveAs ("Mine", false).wasOk());
    menu = f.editor->buildPresetMenu();
    CHECK (menuItem (menu, f.presets.numFactoryPresets() + 1).found);
    CHECK (menuItem (menu, KickerAudioProcessorEditor::renameItem).enabled);
    CHECK (menuItem (menu, KickerAudioProcessorEditor::deleteItem).enabled);

    // Choosing a user preset from the menu loads it.
    f.editor->handlePresetMenuResult (1);
    CHECK (f.presets.currentName() == "Init");
    f.editor->handlePresetMenuResult (f.presets.numFactoryPresets() + 1);
    CHECK (f.presets.currentName() == "Mine");
}

TEST_CASE ("Preset box shows a star while the sound differs from the preset")
{
    EditorFixture f;
    auto& selector = f.editor->getPresetSelector();
    CHECK (selector.getDisplayedText() == "Init");

    f.set (ids::tune, 70.0f);
    f.editor->getNextButton().onClick();
    f.editor->getPreviousButton().onClick();
    CHECK (selector.getDisplayedText() == "Init");

    f.set (ids::tune, 70.0f);
    f.editor->finishSaveAs ("Seventy");
    CHECK (selector.getDisplayedText() == "Seventy");
    f.set (ids::tune, 71.0f);
    f.editor->handlePresetMenuResult (-1); // menu dismissed; the editor still refreshes the box
    CHECK (selector.getDisplayedText() == "Seventy *");
}

TEST_CASE ("Save As, Rename and Delete dialogs drive the preset manager")
{
    EditorFixture f;

    f.editor->beginSaveAs();
    auto* dialog = f.editor->getActiveDialog();
    REQUIRE (dialog != nullptr);
    CHECK (dialog->getParentComponent() == f.editor.get()); // inside the plug-in window, not a separate one
    CHECK (dialog->getTextEditorContents ("name").isEmpty()); // factory preset: no name suggested

    // A bad name reopens the dialog with the reason and the typed name.
    f.editor->finishSaveAs ("Init");
    dialog = f.editor->getActiveDialog();
    REQUIRE (dialog != nullptr);
    CHECK (dialog->getTextEditorContents ("name") == "Init");
    CHECK (f.presets.numPresets() == f.presets.numFactoryPresets());

    f.editor->finishSaveAs ("Mine");
    CHECK (f.fileFor ("Mine").existsAsFile());
    CHECK (f.presets.currentName() == "Mine");

    // Saving under an existing name asks first.
    f.set (ids::tune, 66.0f);
    f.editor->finishSaveAs ("mine");
    dialog = f.editor->getActiveDialog();
    REQUIRE (dialog != nullptr);
    CHECK (dialog->getName() == "Replace Preset");
    CHECK_THAT (storedValue (f.fileFor ("Mine"), ids::tune), WithinAbs (55.0, 1.0e-3));
    f.editor->finishOverwrite ("mine");
    CHECK_THAT (storedValue (f.fileFor ("mine"), ids::tune), WithinAbs (66.0, 1.0e-3));

    f.editor->beginRename();
    dialog = f.editor->getActiveDialog();
    REQUIRE (dialog != nullptr);
    CHECK (dialog->getTextEditorContents ("name") == "mine");
    f.editor->finishRename ("Renamed");
    CHECK (f.fileFor ("Renamed").existsAsFile());
    CHECK (f.editor->getPresetSelector().getDisplayedText() == "Renamed");

    f.editor->beginDelete();
    REQUIRE (f.editor->getActiveDialog() != nullptr);
    f.editor->finishDelete();
    CHECK_FALSE (f.fileFor ("Renamed").exists());
    CHECK (f.editor->getPresetSelector().getDisplayedText() == "Renamed *");

    // With no user preset loaded, Rename and Delete do nothing.
    f.editor->handlePresetMenuResult (1);
    f.editor->beginDelete();
    f.editor->beginRename();
    CHECK (f.presets.currentName() == "Init");
}
