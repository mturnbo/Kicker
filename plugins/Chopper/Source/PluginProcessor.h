#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Sample.h"
#include "SampleHandoff.h"
#include "SamplePlayer.h"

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
    // Frees samples that were replaced once the audio thread has let go of them. The editor calls it on its timer;
    // each new sample also does.
    void freeReplacedSamples();

    // Playback. Until the pads arrive, every MIDI note and the Play button play the whole sample one-shot.
    void requestPlay() { playRequested.store (true); }
    void requestStop() { stopRequested.store (true); }
    bool isPlaying() const { return playheadSeconds.load() >= 0.0; }
    double getPlayheadSeconds() const { return playheadSeconds.load(); } // negative while stopped
    uint32_t getHitCount() const { return hitCount.load(); }           // MIDI notes and Play clicks
    uint32_t getMidiNoteCount() const { return midiNoteCount.load(); } // note-ons from the host only

    juce::AudioFormatManager formats;

private:
    void setSample (std::shared_ptr<const chopper::Sample>);
    double currentPlaybackRate() const;
    void matchHostRate(); // call with sampleLock held

    juce::ThreadPool loader { juce::ThreadPoolOptions().withThreadName ("Chopper loader").withNumberOfThreads (1) };
    std::atomic<int> pendingLoads { 0 };

    // Guards the members below, on the message and loader threads. The audio thread never takes it: it gets
    // the sample from the handoff.
    juce::CriticalSection sampleLock;
    std::shared_ptr<const chopper::Sample> sample;
    juce::String loadError;
    chopper::SampleHandoff handoff;

    // Audio thread.
    chopper::SamplePlayer player;
    const chopper::Sample* playingSample = nullptr;
    std::atomic<bool> playRequested { false };
    std::atomic<bool> stopRequested { false };
    std::atomic<double> playheadSeconds { -1.0 };
    std::atomic<uint32_t> hitCount { 0 };
    std::atomic<uint32_t> midiNoteCount { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopperAudioProcessor)
};
