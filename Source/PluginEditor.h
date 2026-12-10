#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class KickerAudioProcessor;

class KickerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit KickerAudioProcessorEditor (KickerAudioProcessor&);

    void paint (juce::Graphics&) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickerAudioProcessorEditor)
};
