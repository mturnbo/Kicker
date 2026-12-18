#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
// Layout, in plug-in pixels.
const juce::Rectangle<int> headerBounds { 16, 11, 878, 30 };
const juce::Rectangle<int> displayBounds { 16, 56, 878, 210 };
const juce::Rectangle<int> padGridBounds { 16, 281, 342, 320 };
const juce::Rectangle<int> padSettingsBounds { 374, 281, 520, 320 };
const juce::Rectangle<int> hintBounds { 16, 606, 878, 30 };
constexpr double flashMs = 120.0;
}

ChopperAudioProcessorEditor::ChopperAudioProcessorEditor (ChopperAudioProcessor& p)
    : AudioProcessorEditor (&p),
      chopperProcessor (p),
      header ("CHOPPER", chopper::ui::wordmarkFont(), "v" JucePlugin_VersionString),
      padSettings (p.state)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (false);

    // Chopper has only user presets; with none loaded the pill shows Init.
    auto& pill = header.getPresetPill();
    pill.onPrevious = [this] { chopperProcessor.previousPreset(); };
    pill.onNext = [this] { chopperProcessor.nextPreset(); };
    pill.onNameClicked = [this] { showPresetMenu(); };
    addAndMakeVisible (header);

    display.getLoadButton().onClick = [this] { chooseFile(); };
    addAndMakeVisible (display);

    display.getPlayButton().onClick = [this]
    {
        if (chopperProcessor.isPlaying())
            chopperProcessor.requestPause();
        else
            chopperProcessor.requestPlay();
    };
    display.getRewindButton().onClick = [this] { chopperProcessor.requestRewind(); };
    lastMidiNoteCount = p.getMidiNoteCount();

    padGrid.onPadDown = [this] (int pad)
    {
        // An empty pad gets its slice on its first click: from where the pad below it ends, to the next beat.
        chopperProcessor.assignDefaultSlice (pad);
        selectPad (pad);
        chopperProcessor.startAudition (pad);
    };
    padGrid.onPadSelected = [this] (int pad) { selectPad (pad); };
    padGrid.onClearSlice = [this] (int pad)
    {
        chopperProcessor.clearSlice (pad);
        syncWithProcessor();
    };

    display.onSliceDragged = [this] (int pad, chopper::Slice slice)
    {
        chopperProcessor.setSliceForSample (pad, slice, display.getSample().get());
    };
    display.onSliceDragEnded = [this] { chopperProcessor.notifyStateChanged(); };
    display.getSnapButton().onClick = [this] { chopperProcessor.setSnapToBeats (display.getSnapButton().getToggleState()); };
    padGrid.onPadUp = [this] (int pad) { chopperProcessor.stopAudition (pad); };
    addAndMakeVisible (padGrid);
    addAndMakeVisible (padSettings);
    for (int pad = 0; pad < chopper::numPads; ++pad)
        lastPadHits[static_cast<size_t> (pad)] = p.getPadHitCount (pad);
    selectPad (p.getSelectedPad());

    syncWithProcessor();
    setSize (width, height);
    startTimerHz (30);
}

ChopperAudioProcessorEditor::~ChopperAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void ChopperAudioProcessorEditor::syncPresetPill()
{
    const auto name = chopperProcessor.getPresetName();
    header.getPresetPill().setPreset (name.isEmpty() ? juce::String (chopper::PresetLibrary::initName) : name,
                                      chopperProcessor.isPresetModified(), false);
}

void ChopperAudioProcessorEditor::showPresetMenu()
{
    buildPresetMenu().showMenuAsync (juce::PopupMenu::Options().withTargetComponent (header.getPresetPill()),
                                     [safeThis = juce::Component::SafePointer (this)] (int result)
                                     {
                                         if (safeThis != nullptr)
                                             safeThis->handlePresetMenuResult (result);
                                     });
}

juce::PopupMenu ChopperAudioProcessorEditor::buildPresetMenu()
{
    auto& presets = chopperProcessor.presets;
    presets.rescan(); // pick up files added or removed in the Finder

    const auto& names = presets.getNames();
    const int current = chopperProcessor.getCurrentPresetIndex();
    juce::PopupMenu menu;
    menu.addSectionHeader ("User presets");
    if (names.isEmpty())
        menu.addItem (-1, "No presets yet", false);
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i], true, i == current);

    const bool presetLoaded = current >= 0;
    menu.addSeparator();
    menu.addItem (saveItem, "Save", presetLoaded);
    menu.addItem (saveAsItem, juce::String::fromUTF8 ("Save As\xe2\x80\xa6"));
    menu.addItem (renameItem, juce::String::fromUTF8 ("Rename\xe2\x80\xa6"), presetLoaded);
    menu.addItem (deleteItem, juce::String::fromUTF8 ("Delete\xe2\x80\xa6"), presetLoaded);
    menu.addSeparator();
    menu.addItem (initItem, "Init");
    menu.addItem (revealItem, "Reveal Presets in Finder");
    return menu;
}

void ChopperAudioProcessorEditor::handlePresetMenuResult (int result)
{
    if (result == saveItem)
    {
        if (const auto saved = chopperProcessor.savePreset (chopperProcessor.getPresetName(), true); saved.failed())
            showError ("Save Preset", saved.getErrorMessage());
    }
    else if (result == saveAsItem)
    {
        beginSaveAs();
    }
    else if (result == renameItem)
    {
        beginRename();
    }
    else if (result == deleteItem)
    {
        beginDelete();
    }
    else if (result == initItem)
    {
        chopperProcessor.initialise();
    }
    else if (result == revealItem)
    {
        const auto folder = chopperProcessor.presets.getDirectory();
        if (folder.createDirectory().wasOk())
            folder.revealToUser();
    }
    else if (result >= 1 && result <= chopperProcessor.presets.size())
    {
        chopperProcessor.loadPresetAsync (result - 1);
    }
    syncWithProcessor();
}

void ChopperAudioProcessorEditor::showDialog (std::unique_ptr<juce::AlertWindow> dialog, std::function<void (int)> onResult)
{
    if (activeDialog != nullptr)
        activeDialog->exitModalState (0);

    // Shown inside the editor rather than as a separate window, so it stays with the plug-in in the host.
    addAndMakeVisible (*dialog);
    dialog->setCentrePosition (getLocalBounds().getCentre());
    activeDialog = dialog.get();
    dialog.release()->enterModalState (true, juce::ModalCallbackFunction::create (std::move (onResult)), true);
}

void ChopperAudioProcessorEditor::showError (const juce::String& title, const juce::String& message)
{
    auto dialog = std::make_unique<juce::AlertWindow> (title, message, juce::MessageBoxIconType::WarningIcon, this);
    dialog->addButton ("OK", 0, juce::KeyPress (juce::KeyPress::returnKey));
    showDialog (std::move (dialog), [] (int) {});
}

void ChopperAudioProcessorEditor::beginSaveAs (const juce::String& proposedName, const juce::String& error)
{
    juce::String name = proposedName;
    if (name.isEmpty())
        name = chopperProcessor.getPresetName();

    auto dialog = std::make_unique<juce::AlertWindow> ("Save Preset",
                                                       error.isNotEmpty() ? error
                                                                          : "Save the sample, its slices and the pads' settings as a preset.",
                                                       juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", name, "Name");
    dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto* window = dialog.get();
    showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this), window] (int result)
    {
        if (safeThis != nullptr && result == 1)
            safeThis->finishSaveAs (window->getTextEditorContents ("name"));
    });
}

void ChopperAudioProcessorEditor::finishSaveAs (const juce::String& proposedName)
{
    auto& presets = chopperProcessor.presets;
    juce::String name;
    if (const auto valid = chopper::PresetLibrary::validateName (proposedName, name); valid.failed())
    {
        beginSaveAs (proposedName, valid.getErrorMessage());
        return;
    }

    presets.rescan();
    if (const int existing = presets.indexOf (name); existing >= 0)
    {
        // Name the existing preset as it is spelled on disk, which may differ in case from what was typed.
        auto dialog = std::make_unique<juce::AlertWindow> ("Replace Preset",
                                                           "A preset called \"" + presets.getNames()[existing]
                                                               + "\" already exists. Replace it?",
                                                           juce::MessageBoxIconType::NoIcon, this);
        dialog->addButton ("Replace", 1, juce::KeyPress (juce::KeyPress::returnKey));
        dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this), name] (int result)
        {
            if (safeThis != nullptr && result == 1)
                safeThis->finishOverwrite (name);
        });
        return;
    }

    if (const auto saved = chopperProcessor.savePreset (name, false); saved.failed())
        beginSaveAs (name, saved.getErrorMessage());
    syncPresetPill();
}

void ChopperAudioProcessorEditor::finishOverwrite (const juce::String& name)
{
    if (const auto saved = chopperProcessor.savePreset (name, true); saved.failed())
        beginSaveAs (name, saved.getErrorMessage());
    syncPresetPill();
}

void ChopperAudioProcessorEditor::beginRename (const juce::String& proposedName, const juce::String& error)
{
    if (chopperProcessor.getCurrentPresetIndex() < 0)
        return;

    const auto current = chopperProcessor.getPresetName();
    auto dialog = std::make_unique<juce::AlertWindow> ("Rename Preset", error.isNotEmpty() ? error : "Rename \"" + current + "\".",
                                                       juce::MessageBoxIconType::NoIcon, this);
    dialog->addTextEditor ("name", proposedName.isNotEmpty() ? proposedName : current, "Name");
    dialog->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto* window = dialog.get();
    showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this), window] (int result)
    {
        if (safeThis != nullptr && result == 1)
            safeThis->finishRename (window->getTextEditorContents ("name"));
    });
}

void ChopperAudioProcessorEditor::finishRename (const juce::String& name)
{
    if (const auto renamed = chopperProcessor.renameCurrentPreset (name); renamed.failed())
        beginRename (name, renamed.getErrorMessage());
    syncPresetPill();
}

void ChopperAudioProcessorEditor::beginDelete()
{
    if (chopperProcessor.getCurrentPresetIndex() < 0)
        return;

    auto dialog = std::make_unique<juce::AlertWindow> ("Delete Preset",
                                                       "Delete the preset \"" + chopperProcessor.getPresetName()
                                                           + "\"? Its file will be removed. The current sound stays as it is.",
                                                       juce::MessageBoxIconType::NoIcon, this);
    dialog->addButton ("Delete", 1);
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    showDialog (std::move (dialog), [safeThis = juce::Component::SafePointer (this)] (int result)
    {
        if (safeThis != nullptr && result == 1)
            safeThis->finishDelete();
    });
}

void ChopperAudioProcessorEditor::finishDelete()
{
    if (const auto removed = chopperProcessor.deleteCurrentPreset(); removed.failed())
        showError ("Delete Preset", removed.getErrorMessage());
    syncPresetPill();
}

juce::Rectangle<int> ChopperAudioProcessorEditor::getDisplayBounds() const
{
    return displayBounds;
}

void ChopperAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (suite::colours::background);

    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::ui (11.0f));
    g.drawText (juce::String::fromUTF8 ("Click pads in order to chop on the beats  \xc2\xb7  Drag handles, \xe2\x8c\x98 to skip snapping  \xc2\xb7  "
                                        "Pinch or \xe2\x8c\x98-scroll to zoom, double-click a slice to frame it  \xc2\xb7  Right-click a pad to clear it"),
                hintBounds, juce::Justification::centred);
}

void ChopperAudioProcessorEditor::resized()
{
    header.setBounds (headerBounds);
    display.setBounds (displayBounds);
    padGrid.setBounds (padGridBounds);
    padSettings.setBounds (padSettingsBounds);
}

void ChopperAudioProcessorEditor::selectPad (int pad)
{
    chopperProcessor.setSelectedPad (pad);
    padGrid.setSelectedPad (pad);
    padSettings.showPad (pad);
    display.setSlices (chopperProcessor.getSlices(), pad);
}

void ChopperAudioProcessorEditor::chooseFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File(), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.m4a;*.caf");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis = juce::Component::SafePointer (this)] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();
                                  if (safeThis != nullptr && file != juce::File())
                                      safeThis->chopperProcessor.loadFileAsync (file);
                              });
}

bool ChopperAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && chopper::isSupportedSampleFile (juce::File (files[0]));
}

void ChopperAudioProcessorEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    display.setDragHover (true);
}

void ChopperAudioProcessorEditor::fileDragExit (const juce::StringArray&)
{
    display.setDragHover (false);
}

void ChopperAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    display.setDragHover (false);
    if (isInterestedInFileDrag (files))
        chopperProcessor.loadFileAsync (juce::File (files[0]));
}

void ChopperAudioProcessorEditor::timerCallback()
{
    syncWithProcessor();
}

void ChopperAudioProcessorEditor::syncWithProcessor()
{
    syncPresetPill();
    display.setSample (chopperProcessor.getSample());
    display.setError (chopperProcessor.getLoadError());
    display.setLoading (chopperProcessor.isLoading());
    display.setPlayhead (chopperProcessor.getPlayheadSeconds());
    chopperProcessor.freeReplacedSamples();

    display.setPlaying (chopperProcessor.isPlaying());

    const double now = juce::Time::getMillisecondCounterHiRes();
    if (const auto notes = chopperProcessor.getMidiNoteCount(); notes != lastMidiNoteCount)
    {
        lastMidiNoteCount = notes;
        midiLitUntil = now + 150.0;
    }
    display.setMidiLit (now < midiLitUntil);
    display.setSnapToBeats (chopperProcessor.getSnapToBeats());

    const auto slices = chopperProcessor.getSlices();
    display.setSlices (slices, padGrid.getSelectedPad());

    std::array<chopper::ui::PadGrid::PadInfo, chopper::numPads> pads;
    for (int pad = 0; pad < chopper::numPads; ++pad)
    {
        const auto index = static_cast<size_t> (pad);
        const auto value = [&] (const char* name) { return chopperProcessor.state.getRawParameterValue (chopper::padParameterId (pad, name))->load(); };
        pads[index] = { slices[index], value (chopper::padParam::direction) > 0.5f, value (chopper::padParam::mode) > 0.5f };

        if (const auto hits = chopperProcessor.getPadHitCount (pad); hits != lastPadHits[index])
        {
            lastPadHits[index] = hits;
            padLitUntil[index] = now + flashMs;
        }
        padGrid.setLit (pad, now < padLitUntil[index]);
    }
    padGrid.setPads (pads);
}
