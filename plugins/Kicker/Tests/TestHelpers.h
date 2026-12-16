#pragma once

#include <vector>

#include "PluginProcessor.h"

namespace testing
{
// An empty folder for user presets, removed with everything in it at the end of the test.
struct TemporaryPresetFolder
{
    juce::File directory = juce::File::getSpecialLocation (juce::File::tempDirectory)
                               .getNonexistentChildFile ("KickerPresetTest", "", false);
    ~TemporaryPresetFolder() { directory.deleteRecursively(); }
};

// Plays one full-velocity note at sample 0 and returns the left channel.
inline std::vector<float> renderNote (KickerAudioProcessor& processor, double sampleRate, double seconds)
{
    constexpr int blockSize = 256;
    processor.prepareToPlay (sampleRate, blockSize);

    std::vector<float> out;
    juce::AudioBuffer<float> buffer (2, blockSize);
    const auto totalBlocks = static_cast<int> (seconds * sampleRate / blockSize);

    for (int block = 0; block < totalBlocks; ++block)
    {
        juce::MidiBuffer midi;
        if (block == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 36, static_cast<juce::uint8> (127)), 0);

        processor.processBlock (buffer, midi);
        out.insert (out.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + blockSize);
    }

    return out;
}
}
