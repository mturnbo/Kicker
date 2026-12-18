#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <vector>

#include "PluginParameters.h"
#include "Presets.h"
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

    // No factory presets, so hosts see a single program.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState state;

    // User presets. A preset holds every parameter value. The current preset's name is kept on the state tree, so
    // a Set remembers it; an empty name is Init. Call these from the message thread.
    rumbler::PresetLibrary presets;
    juce::String getPresetName() const;             // "" for Init
    int getCurrentPresetIndex() const;              // in presets.getNames(); -1 for Init or a preset that has gone
    // True when any parameter differs from the preset as loaded or saved (or the Set as it was opened), or the
    // preset's file has gone.
    bool isPresetModified() const;
    juce::Result savePreset (const juce::String& name, bool overwrite);
    juce::Result renameCurrentPreset (const juce::String& newName);
    juce::Result deleteCurrentPreset(); // keeps the sound and the name, which then shows as modified
    juce::Result loadPreset (int index);
    juce::Result loadPresetFile (const juce::File&);
    void nextPreset();
    void previousPreset();
    // Every parameter back to its default, and no preset.
    void initialise();

    // What the audio thread last played, for the editor's activity box. -1 before the first note.
    struct Activity
    {
        int note = -1;
        bool sounding = false;
        bool accent = false;
        bool slide = false;
    };
    Activity getActivity() const;

    // The last output, for the scope and spectrum: the mix and each layer (after its level), written by the audio
    // thread into a ring the editor reads. Copies the newest numSamples of channel (0 mix, 1 Squelch, 2 Body,
    // 3 Sub) into destination, oldest first.
    static constexpr int scopeSize = 8192;
    void copyScope (int channel, float* destination, int numSamples) const;
    double getScopeSampleRate() const { return scopeSampleRate.load (std::memory_order_relaxed); }

    // For tests. Read it only while no audio thread is running.
    const rumbler::RumblerEngine& getEngine() const { return engine; }

private:
    void handleMidi (const juce::MidiMessage&);
    void renderChunk (float* output, int numSamples);
    std::vector<float> currentParameterValues() const;
    void setPresetName (const juce::String&);
    void applyPresetState (const juce::XmlElement& stateXml);

    rumbler::ParameterReader parameters;
    rumbler::RumblerEngine engine;

    std::vector<float> squelchScratch, bodyScratch, subScratch;

    std::array<std::array<std::atomic<float>, scopeSize>, 4> scope {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<double> scopeSampleRate { 44100.0 };

    std::atomic<int> activityNote { -1 };
    std::atomic<bool> activitySounding { false };
    std::atomic<bool> activityAccent { false };
    std::atomic<bool> activitySlide { false };

    std::vector<float> presetBaseline;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RumblerAudioProcessor)
};
