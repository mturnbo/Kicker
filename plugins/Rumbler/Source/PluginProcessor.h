#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginParameters.h"
#include "dsp/RumblerEngine.h"

class RumblerAudioProcessor : public juce::AudioProcessor
{
public:
    RumblerAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // How long sound can go on after the last note-off: the longest Body or Sub release, run all the way
    // down to silence (about 8.3 s), plus a margin for the mixer smoothing.
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState state;

private:
    void handleMidi (const juce::MidiMessage&);

    rumbler::ParameterReader parameters;
    rumbler::RumblerEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RumblerAudioProcessor)
};
