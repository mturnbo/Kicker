#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Sample.h"
#include "SampleHandoff.h"
#include "SamplePlayer.h"

class ChopperAudioProcessor : public juce::AudioProcessor,
                              private juce::AsyncUpdater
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
    // current sample in place and sets the load error. A loaded sample tells the host the state has changed,
    // so it offers to save the Set.
    juce::Result loadFile (const juce::File&);
    // Reads the file on Chopper's loader thread. Restoring a state before it finishes cancels it.
    void loadFileAsync (const juce::File&);
    bool isLoading() const { return pendingLoads.load() > 0; }

    std::shared_ptr<const chopper::Sample> getSample() const;
    juce::String getLoadError() const;
    // Frees samples that were replaced once the audio thread has let go of them. The editor calls it on its timer;
    // each new sample also does.
    void freeReplacedSamples();

    // Transport for auditioning: Play resumes where Pause left off (or starts at the beginning), Rewind goes back
    // to the start, playing on if it was playing. The end of the sample stops and goes back to the start.
    // Until the pads arrive, every MIDI note also plays the whole sample from the start.
    void requestPlay() { playRequested.store (true); }
    void requestPause() { pauseRequested.store (true); }
    void requestRewind() { rewindRequested.store (true); }
    bool isPlaying() const { return playing.load(); }
    double getPlayheadSeconds() const { return playheadSeconds.load(); } // playing or paused; negative when stopped
    uint32_t getHitCount() const { return hitCount.load(); }           // MIDI notes and Play clicks
    uint32_t getMidiNoteCount() const { return midiNoteCount.load(); } // note-ons from the host only

    juce::AudioFormatManager formats;

    // Sends the pending "state changed" notification to the host now rather than on the message thread; for tests.
    void sendPendingHostNotification() { handleUpdateNowIfNeeded(); }

private:
    class LoadJob;

    juce::Result loadFileForGeneration (const juce::File&, uint64_t generation, const std::function<bool()>& cancelled);
    void handleAsyncUpdate() override;
    void setSample (std::shared_ptr<const chopper::Sample>); // call with sampleLock held
    double currentPlaybackRate() const;
    void matchHostRate(); // call with sampleLock held

    std::atomic<int> pendingLoads { 0 };

    // Guards the members below, on the message and loader threads. The audio thread never takes it: it gets
    // the sample from the handoff.
    juce::CriticalSection sampleLock;
    std::shared_ptr<const chopper::Sample> sample;
    juce::String loadError;
    chopper::SampleHandoff handoff;
    uint64_t stateGeneration = 0; // goes up when a state is restored, so loads requested before it are dropped

    // The host's rate, from prepareToPlay, for the loader thread and state restores.
    std::atomic<double> hostRate { 44100.0 };

    // Audio thread.
    chopper::SamplePlayer player;
    const chopper::Sample* playingSample = nullptr;
    std::atomic<bool> playRequested { false };
    std::atomic<bool> pauseRequested { false };
    std::atomic<bool> rewindRequested { false };
    std::atomic<bool> playing { false };
    bool paused = false;
    int resumePosition = 0; // where Play continues from while paused
    std::atomic<double> playheadSeconds { -1.0 };
    std::atomic<uint32_t> hitCount { 0 };
    std::atomic<uint32_t> midiNoteCount { 0 };

    // Declared last, so it is destroyed first. The destructor also waits for its job to finish.
    juce::ThreadPool loader { juce::ThreadPoolOptions().withThreadName ("Chopper loader").withNumberOfThreads (1) };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChopperAudioProcessor)
};
