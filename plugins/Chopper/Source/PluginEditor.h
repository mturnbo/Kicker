#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "ui/ChopperTheme.h"
#include "ui/PadGrid.h"
#include "ui/PadSettingsPanel.h"
#include "ui/SampleDisplay.h"

class ChopperAudioProcessor;

class ChopperAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    public juce::FileDragAndDropTarget,
                                    private juce::Timer
{
public:
    static constexpr int width = 910;
    static constexpr int height = 646;

    explicit ChopperAudioProcessorEditor (ChopperAudioProcessor&);
    ~ChopperAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // A file dropped anywhere on the window loads as the sample.
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray& files, int x, int y) override;
    void fileDragExit (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    // For tests.
    chopper::ui::SampleDisplay& getSampleDisplay() { return display; }
    suite::Header& getHeader() { return header; }
    chopper::ui::PadGrid& getPadGrid() { return padGrid; }
    chopper::ui::PadSettingsPanel& getPadSettings() { return padSettings; }
    juce::Rectangle<int> getDisplayBounds() const;

    // Selects a pad: its settings cards show and its slice is highlighted.
    void selectPad (int pad);

    // The preset pill's menu: the user presets, then Save, Save As, Rename, Delete, Init and Reveal in Finder.
    juce::PopupMenu buildPresetMenu();
    void handlePresetMenuResult (int result);
    enum PresetMenuItem
    {
        saveItem = 1000,
        saveAsItem,
        renameItem,
        deleteItem,
        initItem,
        revealItem
    };
    // The dialog open over the editor, if any; for tests.
    juce::AlertWindow* getActiveDialog() const { return activeDialog.getComponent(); }
    void finishSaveAs (const juce::String& name);
    void finishRename (const juce::String& name);
    void finishDelete();

    // Picks up a new sample, load error, slices and hits from the processor. Called by the timer; public so tests
    // can drive it.
    void syncWithProcessor();

private:
    void timerCallback() override;
    void chooseFile();
    void syncPresetPill();
    void showPresetMenu();
    void showDialog (std::unique_ptr<juce::AlertWindow>, std::function<void (int)> onResult);
    void beginSaveAs (const juce::String& proposedName = {}, const juce::String& error = {});
    void finishOverwrite (const juce::String& name);
    void beginRename (const juce::String& proposedName = {}, const juce::String& error = {});
    void beginDelete();
    void showError (const juce::String& title, const juce::String& message);

    ChopperAudioProcessor& chopperProcessor;
    suite::SuiteLookAndFeel lookAndFeel;
    suite::Header header;
    chopper::ui::SampleDisplay display;
    chopper::ui::PadGrid padGrid;
    chopper::ui::PadSettingsPanel padSettings;
    uint32_t lastMidiNoteCount = 0;
    double midiLitUntil = 0.0;
    std::array<uint32_t, chopper::numPads> lastPadHits {};
    std::array<double, chopper::numPads> padLitUntil {};
    std::unique_ptr<juce::FileChooser> fileChooser;
    juce::Component::SafePointer<juce::AlertWindow> activeDialog;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopperAudioProcessorEditor)
};
