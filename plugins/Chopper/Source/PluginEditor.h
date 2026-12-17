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

    // Picks up a new sample, load error, slices and hits from the processor. Called by the timer; public so tests
    // can drive it.
    void syncWithProcessor();

private:
    void timerCallback() override;
    void chooseFile();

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopperAudioProcessorEditor)
};
