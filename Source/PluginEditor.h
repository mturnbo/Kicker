#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

#include "ui/KickerLookAndFeel.h"
#include "ui/Knob.h"
#include "ui/PlayPad.h"
#include "ui/PresetSelector.h"
#include "ui/SpectrumDisplay.h"
#include "ui/WaveformDisplay.h"

class KickerAudioProcessor;

class KickerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int width = 760;
    static constexpr int height = 584;

    explicit KickerAudioProcessorEditor (KickerAudioProcessor&);
    ~KickerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // For tests.
    const std::vector<std::unique_ptr<kicker::ui::Knob>>& getKnobs() const { return knobs; }
    juce::TextButton& getPreviousButton() { return previousButton; }
    juce::TextButton& getNextButton() { return nextButton; }
    kicker::ui::PresetSelector& getPresetSelector() { return presetSelector; }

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
    kicker::ui::PlayPad& getPlayPad() { return playPad; }

private:
    struct Section
    {
        juce::String title;
        juce::Rectangle<int> bounds;
        std::vector<kicker::ui::Knob*> knobs;
    };

    void timerCallback() override;
    void syncPresetBox();
    void showDialog (std::unique_ptr<juce::AlertWindow> dialog, std::function<void (int)> onResult);
    kicker::ui::Knob* addKnob (const char* parameterId, const char* name);

    KickerAudioProcessor& kickerProcessor;
    kicker::ui::KickerLookAndFeel lookAndFeel;

    juce::TextButton previousButton { "<" };
    juce::TextButton nextButton { ">" };
    kicker::ui::PresetSelector presetSelector;
    juce::Component::SafePointer<juce::AlertWindow> activeDialog;
    kicker::ui::WaveformDisplay waveform;
    kicker::ui::SpectrumDisplay spectrum;
    kicker::ui::PlayPad playPad;
    std::vector<std::unique_ptr<kicker::ui::Knob>> knobs;
    std::vector<Section> sections;
    uint32_t lastHitCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickerAudioProcessorEditor)
};
