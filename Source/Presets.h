#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

namespace kicker
{
struct PresetValue
{
    const char* parameterId;
    float value; // plain value, in the parameter's own units (Hz, ms, st, %, dB, choice index)
};

// A factory preset lists only the values that differ from the defaults.
struct FactoryPreset
{
    const char* name;
    std::vector<PresetValue> values;
};

const std::vector<FactoryPreset>& factoryPresets();

// Loads factory presets into the parameter tree. Call from the message thread.
// The current preset is kept as properties on the state tree, so it is saved and restored with it.
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    int numPresets() const;
    juce::StringArray names() const;
    int currentIndex() const;
    juce::String currentName() const;

    void load (int index);
    void next();
    void previous();

private:
    juce::AudioProcessorValueTreeState& state;
};
}
