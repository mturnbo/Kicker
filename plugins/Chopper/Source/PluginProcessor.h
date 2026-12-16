#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Sample.h"

class ChopperAudioProcessor : public juce::AudioProcessor
{
public:
    ChopperAudioProcessor();
    ~ChopperAudioProcessor() override;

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
    double getTailLengthSeconds() const override { return 0.0; }

    // Chopper has no factory presets, so hosts see a single program.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // The sample's audio is saved in the state, so a Set reopens with it even if the file has gone.
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Reads the file on the calling thread (never the audio thread). A refused or unreadable file leaves the
    // current sample in place and sets the load error.
    juce::Result loadFile (const juce::File&);
    // Reads the file on Chopper's loader thread.
    void loadFileAsync (const juce::File&);
    bool isLoading() const { return pendingLoads.load() > 0; }

    std::shared_ptr<const chopper::Sample> getSample() const;
    juce::String getLoadError() const;

    juce::AudioFormatManager formats;

private:
    void setSample (std::shared_ptr<const chopper::Sample>);
    double currentPlaybackRate() const;
    void matchHostRate(); // call with sampleLock held

    juce::ThreadPool loader { juce::ThreadPoolOptions().withThreadName ("Chopper loader").withNumberOfThreads (1) };
    std::atomic<int> pendingLoads { 0 };

    // Read and written on the message and loader threads only; the audio thread doesn't play the sample yet.
    juce::CriticalSection sampleLock;
    std::shared_ptr<const chopper::Sample> sample;
    juce::String loadError;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopperAudioProcessor)
};
