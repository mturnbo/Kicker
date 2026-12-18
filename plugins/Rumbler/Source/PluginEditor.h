#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

#include "ui/Lane.h"

class RumblerAudioProcessor;

// The plain layout for playing the core sound: one lane per layer and one for the voice and output, with
// every parameter on a suite knob, segmented control or Mute button. The full screen replaces it (MTU-89).
class RumblerAudioProcessorEditor : public juce::AudioProcessorEditor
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

private:
    rumbler::ui::Lane& addLane (const char* title, const char* description, juce::Colour accent, int rows);
    void addKnob (rumbler::ui::Lane&, const char* parameterId, const char* name, int column, int row);
    void addSegments (rumbler::ui::Lane&, const char* parameterId, const char* caption, int column, int row, int span = 1);
    void addMute (rumbler::ui::Lane&, const char* parameterId);

    RumblerAudioProcessor& rumblerProcessor;
    suite::SuiteLookAndFeel lookAndFeel;
    suite::Header header;

    std::vector<std::unique_ptr<rumbler::ui::Lane>> lanes;
    std::vector<int> laneRows;
    std::vector<std::unique_ptr<suite::KnobRow>> knobs;
    std::vector<std::unique_ptr<suite::SegmentedControl>> segments;
    std::vector<std::unique_ptr<juce::TextButton>> muteButtons;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> muteAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RumblerAudioProcessorEditor)
};
