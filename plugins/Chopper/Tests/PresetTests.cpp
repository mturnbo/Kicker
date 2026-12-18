#include <catch2/catch_test_macros.hpp>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

namespace
{
// A processor whose presets live in a temporary folder, with a stereo loop loaded and some pads set up.
struct PresetFixture
{
    juce::ScopedJuceInitialiser_GUI gui; // presets are applied on the message thread
    testing::TemporaryFolder folder;
    testing::TemporaryFolder presetFolder;
    ChopperAudioProcessor processor;

    PresetFixture()
    {
        processor.presets.setDirectory (presetFolder.directory);
    }

    void loadLoop (const char* name = "loop.wav", double seconds = 2.0)
    {
        std::vector<double> hits;
        for (double t = 0.0; t < seconds; t += 0.25)
            hits.push_back (t);
        auto audio = testing::clickLoop (hits, seconds, 44100.0);
        juce::AudioBuffer<float> stereo (2, audio.getNumSamples());
        stereo.copyFrom (0, 0, audio, 0, 0, audio.getNumSamples());
        stereo.copyFrom (1, 0, audio, 0, 0, audio.getNumSamples());
        stereo.applyGain (1, 0, stereo.getNumSamples(), 0.5f);
        REQUIRE (processor.loadFile (testing::writeAudioFile (folder.directory.getChildFile (name), stereo, 44100.0, 24)).wasOk());
    }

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

    juce::File fileFor (const juce::String& name) const { return processor.presets.fileFor (name); }
};

void loadAndApply (ChopperAudioProcessor& processor, int index)
{
    processor.loadPresetAsync (index);
    REQUIRE (testing::waitForLoad (processor));
    processor.sendPendingHostNotification(); // applies it, as the message thread would
}

struct StateListener : juce::AudioProcessorListener
{
    int changes = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
    {
        if (details.nonParameterStateChanged)
            ++changes;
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

TEST_CASE ("Presets live in ~/Library/Audio/Presets/mturnbo/Chopper by default")
{
    CHECK (chopper::PresetLibrary::defaultDirectory().getFullPathName().endsWith ("Library/Audio/Presets/mturnbo/Chopper"));
    CHECK (juce::String (chopper::PresetLibrary::fileExtension) == ".chopperpreset");
}

TEST_CASE ("A preset brings back the sample bit for bit, the slices, the pads' settings and Snap")
{
    PresetFixture f;
    f.loadLoop();
    f.set ("pad3_pitch", 7.0f);
    f.set ("pad3_direction", 1.0f);
    f.set ("pad16_cutoff", 1200.0f);
    for (int pad = 1; pad < 5; ++pad)
        REQUIRE (f.processor.assignDefaultSlice (pad));
    f.processor.setSlice (9, { 1.23456789012345, 1.5 });
    f.processor.setSnapToBeats (false);
    const auto savedSample = f.processor.getSample();
    const auto savedSlices = f.processor.getSlices();

    REQUIRE (f.processor.savePreset ("  Amen Chops ", false).wasOk());
    CHECK (f.fileFor ("Amen Chops").existsAsFile());
    CHECK (f.processor.getPresetName() == "Amen Chops"); // trimmed
    CHECK_FALSE (f.processor.isPresetModified());

    ChopperAudioProcessor other;
    other.presets.setDirectory (f.presetFolder.directory);
    REQUIRE (other.presets.getNames() == juce::StringArray { "Amen Chops" });
    loadAndApply (other, 0);

    const auto loaded = other.getSample();
    REQUIRE (loaded != nullptr);
    CHECK (loaded->fileName == "loop.wav");
    CHECK (juce::exactlyEqual (loaded->originalSampleRate, 44100.0));
    CHECK (testing::buffersEqual (loaded->original, savedSample->original));
    for (size_t pad = 0; pad < savedSlices.size(); ++pad)
    {
        CHECK (juce::exactlyEqual (other.getSlice (static_cast<int> (pad)).start, savedSlices[pad].start));
        CHECK (juce::exactlyEqual (other.getSlice (static_cast<int> (pad)).end, savedSlices[pad].end));
    }
    for (auto* parameter : f.processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        INFO (ranged->getParameterID());
        CHECK (std::abs (other.state.getParameter (ranged->getParameterID())->getValue() - ranged->getValue()) < 1.0e-6f);
    }
    CHECK_FALSE (other.getSnapToBeats());
    CHECK (other.getPresetName() == "Amen Chops");
    CHECK (other.getCurrentPresetIndex() == 0);
    CHECK_FALSE (other.isPresetModified());
    CHECK (other.getLoadError().isEmpty());
}

TEST_CASE ("The modified mark follows parameters, slices, the sample and Snap")
{
    PresetFixture f;
    f.loadLoop();
    REQUIRE (f.processor.savePreset ("Base", false).wasOk());
    CHECK_FALSE (f.processor.isPresetModified());

    f.set ("pad1_volume", -6.0f);
    CHECK (f.processor.isPresetModified());
    f.set ("pad1_volume", 0.0f);
    CHECK_FALSE (f.processor.isPresetModified());

    REQUIRE (f.processor.assignDefaultSlice (1));
    CHECK (f.processor.isPresetModified());
    f.processor.clearSlice (1);
    CHECK_FALSE (f.processor.isPresetModified());

    f.processor.setSnapToBeats (false);
    CHECK (f.processor.isPresetModified());
    f.processor.setSnapToBeats (true);

    f.loadLoop ("other.wav", 1.0);
    CHECK (f.processor.isPresetModified());

    // Saving again (Save is Save As under the current name) clears it.
    REQUIRE (f.processor.savePreset (f.processor.getPresetName(), true).wasOk());
    CHECK_FALSE (f.processor.isPresetModified());

    // A preset whose file has gone shows as modified.
    REQUIRE (f.fileFor ("Base").deleteFile());
    f.processor.presets.rescan();
    CHECK (f.processor.getCurrentPresetIndex() == -1);
    CHECK (f.processor.isPresetModified());
}

TEST_CASE ("Init clears the sample, the slices and the pads, and turns Snap back on")
{
    PresetFixture f;
    f.loadLoop();
    f.set ("pad2_pitch", -12.0f);
    f.processor.setSnapToBeats (false);
    REQUIRE (f.processor.savePreset ("Before Init", false).wasOk());

    StateListener listener;
    f.processor.addListener (&listener);
    f.processor.initialise();
    f.processor.sendPendingHostNotification();
    f.processor.removeListener (&listener);

    CHECK (f.processor.getSample() == nullptr);
    for (const auto& slice : f.processor.getSlices())
        CHECK (slice.isEmpty());
    CHECK (std::abs (f.get ("pad2_pitch")) < 1.0e-4f);
    CHECK (f.processor.getSnapToBeats());
    CHECK (f.processor.getPresetName().isEmpty());
    CHECK (f.processor.getCurrentPresetIndex() == -1);
    CHECK_FALSE (f.processor.isPresetModified());
    CHECK (listener.changes == 1); // the Set is marked as changed
    CHECK (f.fileFor ("Before Init").existsAsFile()); // the preset itself is untouched
}

TEST_CASE ("Loading a preset tells the host and replaces a file load still in flight")
{
    PresetFixture f;
    f.loadLoop();
    REQUIRE (f.processor.savePreset ("Saved", false).wasOk());
    const auto saved = f.processor.getSample();
    f.processor.initialise();
    f.processor.sendPendingHostNotification();

    StateListener listener;
    f.processor.addListener (&listener);
    loadAndApply (f.processor, 0);
    CHECK (listener.changes == 1);
    CHECK (f.processor.getSample() != nullptr);
    CHECK (f.processor.getPresetName() == "Saved");
    f.processor.removeListener (&listener);

    // A restored Set drops a preset that was still loading.
    juce::MemoryBlock empty;
    ChopperAudioProcessor blank;
    blank.getStateInformation (empty);
    f.processor.initialise();
    f.processor.loadPresetAsync (0);
    f.processor.setStateInformation (empty.getData(), static_cast<int> (empty.getSize()));
    REQUIRE (testing::waitForLoad (f.processor));
    f.processor.sendPendingHostNotification();
    CHECK (f.processor.getSample() == nullptr);
}

TEST_CASE ("A damaged, oversized or foreign preset file is refused and changes nothing")
{
    PresetFixture f;
    f.loadLoop();
    f.set ("pad4_pan", 50.0f);
    REQUIRE (f.processor.savePreset ("Good", false).wasOk());
    const auto good = juce::parseXML (f.fileFor ("Good"));
    REQUIRE (good != nullptr);

    // The sound to be kept: a different sample and setting, under the "Good" name.
    f.loadLoop ("keep.wav", 1.0);
    f.set ("pad4_pan", -30.0f);
    const auto sampleBefore = f.processor.getSample();
    const auto slicesBefore = f.processor.getSlices();

    const auto damagedSample = [&] (const std::function<void (juce::XmlElement&)>& damage)
    {
        auto xml = std::make_unique<juce::XmlElement> (*good);
        damage (*xml->getChildByName ("ChopperState")->getChildByName ("Sample"));
        return xml;
    };

    juce::String expectedReason;
    std::unique_ptr<juce::XmlElement> bad;
    juce::String rawText;
    SECTION ("not XML")
    {
        rawText = "this isn't a preset";
        expectedReason = "isn't a Chopper preset";
    }
    SECTION ("another plug-in's preset")
    {
        rawText = "<KickerPreset formatVersion=\"1\"><PARAM id=\"tune\" value=\"50\"/></KickerPreset>";
        expectedReason = "isn't a Chopper preset";
    }
    SECTION ("a preset from a newer Chopper")
    {
        bad = std::make_unique<juce::XmlElement> (*good);
        bad->setAttribute ("formatVersion", 99);
        expectedReason = "newer Chopper";
    }
    SECTION ("truncated audio")
    {
        bad = damagedSample ([] (juce::XmlElement& s) { s.setAttribute ("flac", s.getStringAttribute ("flac").dropLastCharacters (5000)); });
        expectedReason = "damaged";
    }
    SECTION ("a huge declared audio size")
    {
        bad = damagedSample ([] (juce::XmlElement& s) { s.setAttribute ("flac", "2000000000.AAAA"); });
        expectedReason = "damaged";
    }
    SECTION ("an unsupported sample rate")
    {
        bad = damagedSample ([] (juce::XmlElement& s) { s.setAttribute ("originalSampleRate", 1.0e9); });
        expectedReason = "sample rate";
    }
    SECTION ("a file larger than any preset can be")
    {
        const auto file = f.fileFor ("Huge");
        {
            juce::FileOutputStream out (file);
            REQUIRE (out.openedOk());
            REQUIRE (out.setPosition (ChopperAudioProcessor::maxPresetBytes + 1));
            out.writeByte (0);
        }
        rawText = {};
        expectedReason = "too large";
    }

    const auto file = f.fileFor ("Huge");
    if (bad != nullptr)
        REQUIRE (bad->writeTo (file));
    else if (rawText.isNotEmpty())
        REQUIRE (file.replaceWithText (rawText));

    f.processor.presets.rescan();
    const int index = f.processor.presets.indexOf ("Huge");
    REQUIRE (index >= 0);
    loadAndApply (f.processor, index);

    INFO (f.processor.getLoadError());
    CHECK (f.processor.getLoadError().contains ("Couldn't load the preset \"Huge\""));
    CHECK (f.processor.getLoadError().contains (expectedReason));
    CHECK (f.processor.getSample() == sampleBefore);
    const auto slicesAfter = f.processor.getSlices();
    for (size_t pad = 0; pad < slicesAfter.size(); ++pad)
        CHECK (juce::exactlyEqual (slicesAfter[pad].end, slicesBefore[pad].end));
    CHECK (std::abs (f.get ("pad4_pan") + 30.0f) < 0.01f);
    CHECK (f.processor.getPresetName() == "Good");

    // The synchronous path refuses it the same way.
    CHECK (f.processor.loadPresetFile (file).failed());
    CHECK (f.processor.getSample() == sampleBefore);
}

TEST_CASE ("Names are trimmed and checked; Init is reserved")
{
    juce::String trimmed;
    CHECK (chopper::PresetLibrary::validateName ("  Breaks  ", trimmed).wasOk());
    CHECK (trimmed == "Breaks");
    CHECK (chopper::PresetLibrary::validateName ("   ", trimmed).failed());
    CHECK (chopper::PresetLibrary::validateName (juce::String::repeatedString ("x", 65), trimmed).failed());
    CHECK (chopper::PresetLibrary::validateName (juce::String::repeatedString ("x", 64), trimmed).wasOk());
    CHECK (chopper::PresetLibrary::validateName ("a/b", trimmed).failed());
    CHECK (chopper::PresetLibrary::validateName ("a:b", trimmed).failed());
    CHECK (chopper::PresetLibrary::validateName (".hidden", trimmed).failed());
    CHECK (chopper::PresetLibrary::validateName ("init", trimmed).failed());
}

TEST_CASE ("The arrows step through presets by name, from Init to the first or last, and wrap")
{
    PresetFixture f;
    f.processor.nextPreset(); // no presets: nothing happens
    CHECK_FALSE (f.processor.isLoading());

    for (const auto* name : { "Loop 10", "beat", "Loop 2" })
    {
        f.set ("pad1_pitch", static_cast<float> (juce::String (name).length()));
        REQUIRE (f.processor.savePreset (name, false).wasOk());
    }
    CHECK (f.processor.presets.getNames() == juce::StringArray { "beat", "Loop 2", "Loop 10" });
    // A file that isn't named the way Chopper names presets is left out; so is a different extension.
    f.fileFor ("Init").replaceWithText ("x");
    f.presetFolder.directory.getChildFile ("notes.txt").replaceWithText ("x");
    f.processor.presets.rescan();
    CHECK (f.processor.presets.size() == 3);

    const auto step = [&f] (bool forward)
    {
        if (forward)
            f.processor.nextPreset();
        else
            f.processor.previousPreset();
        REQUIRE (testing::waitForLoad (f.processor));
        f.processor.sendPendingHostNotification();
        return f.processor.getPresetName();
    };

    f.processor.initialise();
    CHECK (step (true) == "beat");
    CHECK (step (true) == "Loop 2");
    CHECK (step (true) == "Loop 10");
    CHECK (step (true) == "beat"); // wraps
    CHECK (step (false) == "Loop 10");
    f.processor.initialise();
    CHECK (step (false) == "Loop 10");
    CHECK (std::abs (f.get ("pad1_pitch") - 7.0f) < 1.0e-4f);
}

TEST_CASE ("Save needs overwrite for an existing name, in any case")
{
    PresetFixture f;
    f.set ("pad1_pitch", 1.0f);
    REQUIRE (f.processor.savePreset ("kit", false).wasOk());
    f.set ("pad1_pitch", 2.0f);
    CHECK (f.processor.savePreset ("Kit", false).failed());
    REQUIRE (f.processor.savePreset ("Kit", true).wasOk());
    CHECK (f.processor.presets.getNames() == juce::StringArray { "Kit" });
    CHECK (f.processor.getPresetName() == "Kit");
    CHECK (f.processor.savePreset ("Init", false).failed());
}

TEST_CASE ("Rename moves the file and keeps the preset current; Delete keeps the sound and the name")
{
    PresetFixture f;
    f.loadLoop();
    REQUIRE (f.processor.savePreset ("First", false).wasOk());
    REQUIRE (f.processor.savePreset ("Second", false).wasOk());

    REQUIRE (f.processor.renameCurrentPreset ("Renamed").wasOk());
    CHECK (f.processor.getPresetName() == "Renamed");
    CHECK_FALSE (f.fileFor ("Second").exists());
    CHECK (f.fileFor ("Renamed").existsAsFile());
    CHECK_FALSE (f.processor.isPresetModified());

    CHECK (f.processor.renameCurrentPreset ("first").failed()); // taken
    REQUIRE (f.processor.renameCurrentPreset ("RENAMED").wasOk()); // case only
    CHECK (f.processor.presets.getNames().contains ("RENAMED", false));
    CHECK (f.processor.getPresetName() == "RENAMED");

    const auto sample = f.processor.getSample();
    REQUIRE (f.processor.deleteCurrentPreset().wasOk());
    CHECK_FALSE (f.fileFor ("RENAMED").exists());
    CHECK (f.processor.getPresetName() == "RENAMED");
    CHECK (f.processor.isPresetModified()); // its file has gone
    CHECK (f.processor.getSample() == sample);
    CHECK (f.processor.presets.getNames() == juce::StringArray { "First" });

    // A preset that has gone can't be renamed or deleted again.
    CHECK (f.processor.renameCurrentPreset ("x").failed());
    CHECK (f.processor.deleteCurrentPreset().failed());
}

TEST_CASE ("A Set reopens on its preset's name, unmodified")
{
    PresetFixture f;
    f.loadLoop();
    REQUIRE (f.processor.savePreset ("In The Set", false).wasOk());
    f.set ("pad1_volume", -3.0f); // saved in the Set, not the preset

    juce::MemoryBlock block;
    f.processor.getStateInformation (block);
    ChopperAudioProcessor reopened;
    reopened.presets.setDirectory (f.presetFolder.directory);
    reopened.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
    CHECK (reopened.getPresetName() == "In The Set");
    CHECK (reopened.getCurrentPresetIndex() == 0);
    CHECK_FALSE (reopened.isPresetModified()); // compared with the Set as it was saved
}

TEST_CASE ("Loading presets while the audio thread renders is safe")
{
    PresetFixture f;
    f.processor.prepareToPlay (44100.0, 64);
    f.loadLoop();
    for (int pad = 1; pad < 8; ++pad)
        f.processor.assignDefaultSlice (pad);
    REQUIRE (f.processor.savePreset ("A", false).wasOk());
    f.loadLoop ("b.wav", 1.5);
    REQUIRE (f.processor.savePreset ("B", false).wasOk());

    std::atomic<bool> done { false };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> block (2, 64);
        int note = 0;
        while (! done.load())
        {
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 36 + note++ % chopper::numPads, 1.0f), 0);
            f.processor.processBlock (block, midi);
        }
    });

    for (int i = 0; i < 20; ++i)
    {
        loadAndApply (f.processor, i % 2);
        f.processor.freeReplacedSamples();
        if (i % 5 == 0)
            f.processor.initialise();
    }
    done.store (true);
    audio.join();
    CHECK (f.processor.getPresetName() == "B");
}

TEST_CASE ("The preset pill shows the preset, and its menu saves, loads, renames, deletes and inits")
{
    PresetFixture f;
    std::unique_ptr<ChopperAudioProcessorEditor> editor (dynamic_cast<ChopperAudioProcessorEditor*> (f.processor.createEditor()));
    auto& pill = editor->getHeader().getPresetPill();
    CHECK (pill.getDisplayedText() == "Init");
    CHECK (pill.getBadgeText() == "USER");
    CHECK (pill.getPreviousButton().isVisible());
    CHECK (pill.getNextButton().isVisible());

    auto menu = editor->buildPresetMenu();
    CHECK_FALSE (menuItem (menu, -1).enabled); // "No presets yet"
    CHECK_FALSE (menuItem (menu, ChopperAudioProcessorEditor::saveItem).enabled);
    CHECK (menuItem (menu, ChopperAudioProcessorEditor::saveAsItem).enabled);
    CHECK_FALSE (menuItem (menu, ChopperAudioProcessorEditor::renameItem).enabled);
    CHECK_FALSE (menuItem (menu, ChopperAudioProcessorEditor::deleteItem).enabled);
    CHECK (menuItem (menu, ChopperAudioProcessorEditor::initItem).enabled);
    CHECK (menuItem (menu, ChopperAudioProcessorEditor::revealItem).found);

    f.loadLoop();
    editor->syncWithProcessor();
    CHECK (pill.getDisplayedText() == "Init *");

    // Save As: a bad name reopens the dialog with the reason and the typed name.
    editor->finishSaveAs ("init");
    REQUIRE (editor->getActiveDialog() != nullptr);
    CHECK (editor->getActiveDialog()->getParentComponent() == editor.get());
    CHECK (editor->getActiveDialog()->getTextEditorContents ("name") == "init");
    editor->finishSaveAs ("My Loop");
    CHECK (f.fileFor ("My Loop").existsAsFile());
    CHECK (pill.getDisplayedText() == "My Loop");

    menu = editor->buildPresetMenu();
    CHECK (menuItem (menu, 1).ticked);
    CHECK (menuItem (menu, ChopperAudioProcessorEditor::saveItem).enabled);
    CHECK (menuItem (menu, ChopperAudioProcessorEditor::renameItem).enabled);

    // Save overwrites the current preset in place.
    f.set ("pad1_pitch", 5.0f);
    editor->syncWithProcessor();
    CHECK (pill.getDisplayedText() == "My Loop *");
    editor->handlePresetMenuResult (ChopperAudioProcessorEditor::saveItem);
    CHECK (pill.getDisplayedText() == "My Loop");

    // Save As over an existing name asks first.
    editor->finishSaveAs ("my loop");
    REQUIRE (editor->getActiveDialog() != nullptr);
    CHECK (editor->getActiveDialog()->getName() == "Replace Preset");

    editor->finishRename ("Renamed");
    CHECK (pill.getDisplayedText() == "Renamed");

    editor->handlePresetMenuResult (ChopperAudioProcessorEditor::initItem);
    CHECK (pill.getDisplayedText() == "Init");
    CHECK (f.processor.getSample() == nullptr);

    // Choosing it from the menu loads it in the background.
    editor->handlePresetMenuResult (1);
    REQUIRE (testing::waitForLoad (f.processor));
    f.processor.sendPendingHostNotification();
    editor->syncWithProcessor();
    CHECK (pill.getDisplayedText() == "Renamed");
    CHECK (editor->getSampleDisplay().getTitleText() == "loop.wav");
    CHECK (editor->getPadSettings().findControl (chopper::padParam::pitch) != nullptr);

    editor->finishDelete();
    CHECK_FALSE (f.fileFor ("Renamed").exists());
    CHECK (pill.getDisplayedText() == "Renamed *");
    CHECK (f.processor.getSample() != nullptr); // the sound stays

    if (auto* dialog = editor->getActiveDialog())
        dialog->exitModalState (0);
    editor.reset();
}
