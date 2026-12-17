#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Pads.h"
#include "Sample.h"
#include "SampleHandoff.h"
#include "SamplePlayer.h"
#include "SliceEngine.h"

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

    // The state holds the pads' parameters, their slices and the sample's audio, so a Set reopens with the
    // sample even if the file has gone.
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

    // The pads' slices, in seconds. Loading a file gives pad 1 a slice up to the first beat and leaves the others
    // empty; a restored state brings its own. Any thread but the audio thread may set them.
    // Not for the audio thread: these wait for a write in progress to finish.
    chopper::Slice getSlice (int pad) const;
    chopper::Slices getSlices() const;
    void setSlice (int pad, chopper::Slice);
    // Gives an empty pad its default slice (see chopper::nextDefaultSlice). Returns false, changing nothing, if
    // the pad has a slice already or there's no sample.
    bool assignDefaultSlice (int pad);
    // Sets a slice only if the given sample is still the loaded one, so an edit begun on a sample that has since
    // been replaced (by a load or a restore) can't land on the new one. Returns whether it was set.
    bool setSliceForSample (int pad, chopper::Slice, const chopper::Sample* editedSample);
    void clearSlice (int pad);

    // Whether slice handles snap to beats. Saved in the state; on by default.
    bool getSnapToBeats() const { return snapToBeats.load(); }
    void setSnapToBeats (bool);

    // Tells the host the state has changed, so it offers to save the Set: after editing a slice, for example.
    void notifyStateChanged() { triggerAsyncUpdate(); }

    // Plays a pad as a full-velocity note would, from the message thread: the grid's click to audition.
    // A gate-mode pad plays until stopAudition.
    void startAudition (int pad);
    void stopAudition (int pad);
    uint32_t getPadHitCount (int pad) const; // MIDI notes and auditions, for the grid's flash
    int getNumActiveVoices() const { return activeVoices.load(); }

    // The pad whose settings the editor shows. Kept here so it survives closing the editor; not saved.
    int getSelectedPad() const { return selectedPad; }
    void setSelectedPad (int pad) { selectedPad = juce::jlimit (0, chopper::numPads - 1, pad); }

    // Transport for previewing the whole sample: Play resumes where Pause left off (or starts at the beginning),
    // Rewind goes back to the start, playing on if it was playing. The end of the sample stops and goes back to
    // the start. MIDI notes play the pads, not this.
    void requestPlay() { playRequested.store (true); }
    void requestPause() { pauseRequested.store (true); }
    void requestRewind() { rewindRequested.store (true); }
    bool isPlaying() const { return playing.load(); }
    double getPlayheadSeconds() const { return playheadSeconds.load(); } // playing or paused; negative when stopped
    uint32_t getHitCount() const { return hitCount.load(); }           // pad hits and Play clicks
    uint32_t getMidiNoteCount() const { return midiNoteCount.load(); } // note-ons from the host only

    juce::AudioFormatManager formats;
    juce::AudioProcessorValueTreeState state { *this, nullptr, "Parameters", chopper::createParameterLayout() };

    // Sends the pending "state changed" notification to the host now rather than on the message thread; for tests.
    void sendPendingHostNotification() { handleUpdateNowIfNeeded(); }

private:
    class LoadJob;

    juce::Result loadFileForGeneration (const juce::File&, uint64_t generation, const std::function<bool()>& cancelled);
    void handleAsyncUpdate() override;
    void setSample (std::shared_ptr<const chopper::Sample>); // call with sampleLock held
    void setSlices (const chopper::Slices&);
    void triggerPad (int pad, float velocity, const chopper::Sample*) noexcept;
    void resetParametersToDefaults();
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

    // Each pad's slice in a seqlock, so the audio thread reads a start and end that belong together without
    // locking. Writers take sliceWriteLock, so there's only ever one.
    struct SliceSlot
    {
        std::atomic<uint32_t> version { 0 }; // odd while being written
        std::atomic<double> start { 0.0 };
        std::atomic<double> end { 0.0 };
    };
    std::array<SliceSlot, chopper::numPads> sliceSlots;
    // The audio thread's read: never blocks, and gives an empty slice if a write stays in progress.
    chopper::Slice readSliceForPlayback (int pad) const noexcept;
    juce::CriticalSection sliceWriteLock;
    std::atomic<bool> snapToBeats { true };
    std::array<std::atomic<uint32_t>, chopper::numPads> padHits {};
    std::atomic<uint32_t> auditionStarts { 0 }; // one bit per pad
    std::atomic<uint32_t> auditionStops { 0 };
    std::atomic<int> activeVoices { 0 };
    int selectedPad = 0;

    // Audio thread.
    chopper::PadParameterReader padReader { state };
    std::array<chopper::PadSettings, chopper::numPads> padSettings;
    chopper::SliceEngine engine;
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
