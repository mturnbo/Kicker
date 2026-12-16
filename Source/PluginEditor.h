#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

#include "ui/KickerTheme.h"
#include "ui/SpectrumDisplay.h"
#include "ui/WaveformDisplay.h"

class KickerAudioProcessor;

class KickerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int width = 910;
    static constexpr int height = 646;

    explicit KickerAudioProcessorEditor (KickerAudioProcessor&);
    ~KickerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // For tests.
    const std::vector<std::unique_ptr<suite::KnobRow>>& getKnobs() const { return knobs; }
    suite::SegmentedControl& getDriveModeControl() { return driveMode; }
    const std::vector<std::unique_ptr<suite::ModuleCard>>& getCards() const { return cards; }
    const std::vector<std::unique_ptr<suite::FlowGlyph>>& getGlyphs() const { return glyphs; }
    juce::Button& getPreviousButton() { return header.getPresetPill().getPreviousButton(); }
    juce::Button& getNextButton() { return header.getPresetPill().getNextButton(); }
    suite::PresetPill& getPresetSelector() { return header.getPresetPill(); }
    suite::Header& getHeader() { return header; }
    juce::Rectangle<int> getDisplayBounds() const;

    // The preset menu: presets are items 1..n in list order, then these.
    enum PresetMenuItem
    {
        saveAsItem = 1000,
        renameItem,
        deleteItem
    };
    juce::PopupMenu buildPresetMenu();
    void handlePresetMenuResult (int result);

    // Name and confirmation dialogs. They are AlertWindows shown inside the editor with async callbacks
    // (plug-ins must not run modal loops); the finish functions are what the callbacks call.
    void beginSaveAs (const juce::String& proposedName = {}, const juce::String& error = {});
    void finishSaveAs (const juce::String& name);
    void finishOverwrite (const juce::String& name);
    void beginRename (const juce::String& proposedName = {}, const juce::String& error = {});
    void finishRename (const juce::String& name);
    void beginDelete();
    void finishDelete();
    juce::AlertWindow* getActiveDialog() const { return activeDialog.getComponent(); }
    kicker::ui::WaveformDisplay& getWaveformDisplay() { return waveform; }
    kicker::ui::SpectrumDisplay& getSpectrumDisplay() { return spectrum; }
    suite::PlayBar& getPlayPad() { return playBar; }

    // Called when the preset name is clicked; opens the preset menu.
    void showPresetMenu();

    // Picks up preset changes and new hits from the processor. Called by the timer; public so tests can drive it.
    void syncWithProcessor();

private:
    void timerCallback() override;
    void syncPresetBox();
    void showDialog (std::unique_ptr<juce::AlertWindow> dialog, std::function<void (int)> onResult);
    suite::ModuleCard& addCard (const char* title, juce::Colour accent);
    void addKnob (suite::ModuleCard& card, const char* parameterId, const char* name);

    KickerAudioProcessor& kickerProcessor;
    suite::SuiteLookAndFeel lookAndFeel;

    suite::Header header;
    juce::Component::SafePointer<juce::AlertWindow> activeDialog;
    kicker::ui::WaveformDisplay waveform;
    kicker::ui::SpectrumDisplay spectrum;
    suite::PlayBar playBar;
    std::vector<std::unique_ptr<suite::ModuleCard>> cards;
    std::vector<std::unique_ptr<suite::FlowGlyph>> glyphs;
    std::vector<std::unique_ptr<suite::KnobRow>> knobs;
    suite::SegmentedControl driveMode;
    uint32_t lastHitCount = 0;
    uint32_t lastMidiNoteCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickerAudioProcessorEditor)
};
