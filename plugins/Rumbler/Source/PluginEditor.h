#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

#include "ui/Controls.h"
#include "ui/Lane.h"
#include "ui/OutputDisplay.h"

class RumblerAudioProcessor;

// The main screen, as in the approved draft: header with the preset pill, the output display, the Squelch, Body
// and Sub lanes on the left, and the Drive and Output cards on the right, joined by flow chevrons. LFO shape,
// sync, target and retrigger (with Osc 2 Fine) open from the Body lane's settings button (three dots); the voice settings
// (glide mode, accent threshold, velocity, bend range, mod wheel) from the Output card's settings button.
class RumblerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int width = 910;
    static constexpr int height = 806;

    explicit RumblerAudioProcessorEditor (RumblerAudioProcessor&);
    ~RumblerAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // For tests.
    const std::vector<std::unique_ptr<suite::KnobRow>>& getKnobs() const { return knobs; }
    const std::vector<std::unique_ptr<suite::SegmentedControl>>& getSegments() const { return segments; }
    const std::vector<std::unique_ptr<juce::TextButton>>& getMuteButtons() const { return muteButtons; }
    const std::vector<std::unique_ptr<rumbler::ui::Lane>>& getLanes() const { return lanes; }
    const std::vector<std::unique_ptr<suite::ModuleCard>>& getCards() const { return cards; }
    const std::vector<std::unique_ptr<rumbler::ui::LevelControl>>& getLevels() const { return levels; }
    const std::vector<std::unique_ptr<rumbler::ui::EnvelopeGroup>>& getEnvelopes() const { return envelopes; }
    rumbler::ui::OutputDisplay& getDisplay() { return display; }
    rumbler::ui::ActivityBox& getActivityBox() { return *activity; }
    suite::Header& getHeader() { return header; }
    suite::KnobRow& getLfoRateKnob() { return *lfoRate; }
    suite::KnobRow& getLfoDivisionKnob() { return *lfoDivision; }
    juce::Button& getMoreButton() { return *moreButton; }
    juce::Button& getVoiceButton() { return *voiceButton; }

    // The settings panels' contents, as the buttons open them. The editor keeps no pointer to an open panel.
    std::unique_ptr<juce::Component> createMorePanel();
    std::unique_ptr<juce::Component> createVoicePanel();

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
    void syncPresetPill();

private:
    void timerCallback() override;

    rumbler::ui::Lane& addLane (const char* title, const char* description, juce::Colour accent, int rows);
    suite::KnobRow& addKnob (rumbler::ui::Lane&, const char* parameterId, const char* name, int column, int row);
    void addSegments (rumbler::ui::Lane&, const char* parameterId, const char* caption, int column, int row, int span = 1);
    void addEnvelope (rumbler::ui::Lane&, const char* name, const std::array<const char*, 4>& ids, int column, int row);
    void addLevelAndMute (rumbler::ui::Lane&, const char* levelId, const char* muteId);
    suite::ModuleCard& addCard (const char* title, juce::Colour accent);
    void addCardKnob (suite::ModuleCard&, const char* parameterId, const char* name);
    void addCardSegments (suite::ModuleCard&, const char* parameterId, const char* caption);
    void showPanel (std::unique_ptr<juce::Component> content, juce::Component& anchor);
    void updateLfoRateKnob (bool synced);

    void showPresetMenu();
    void showDialog (std::unique_ptr<juce::AlertWindow>, std::function<void (int)> onResult);
    void showError (const juce::String& title, const juce::String& message);
    void beginSaveAs (const juce::String& proposedName = {}, const juce::String& error = {});
    void finishOverwrite (const juce::String& name);
    void beginRename (const juce::String& proposedName = {}, const juce::String& error = {});
    void beginDelete();
    void finishDelete();

    RumblerAudioProcessor& rumblerProcessor;
    suite::SuiteLookAndFeel lookAndFeel;
    suite::Header header;
    rumbler::ui::OutputDisplay display;
    juce::TooltipWindow tooltips { this, 600 };

    std::vector<std::unique_ptr<rumbler::ui::Lane>> lanes;
    std::vector<std::unique_ptr<suite::ModuleCard>> cards;
    std::vector<std::unique_ptr<suite::FlowGlyph>> glyphs;
    std::vector<std::unique_ptr<suite::KnobRow>> knobs;
    std::vector<std::unique_ptr<suite::SegmentedControl>> segments;
    std::vector<std::unique_ptr<rumbler::ui::EnvelopeGroup>> envelopes;
    std::vector<std::unique_ptr<rumbler::ui::LevelControl>> levels;
    std::vector<std::unique_ptr<juce::TextButton>> muteButtons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> muteAttachments;
    std::unique_ptr<rumbler::ui::ActivityBox> activity;
    std::unique_ptr<rumbler::ui::Note> subNote;
    std::unique_ptr<rumbler::ui::Note> driveNote;
    std::unique_ptr<rumbler::ui::TitleButton> moreButton;
    std::unique_ptr<rumbler::ui::TitleButton> voiceButton;
    suite::KnobRow* lfoRate = nullptr;
    suite::KnobRow* lfoDivision = nullptr;
    std::unique_ptr<juce::ParameterAttachment> lfoSyncAttachment;
    juce::Component::SafePointer<juce::AlertWindow> activeDialog;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RumblerAudioProcessorEditor)
};
