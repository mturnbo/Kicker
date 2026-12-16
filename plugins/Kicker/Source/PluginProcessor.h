#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Parameters.h"
#include "PluginParameters.h"
#include "Presets.h"
#include "dsp/KickVoice.h"

class KickerAudioProcessor : public juce::AudioProcessor
{
public:
    KickerAudioProcessor();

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
    // How long one hit can ring after its note-on: the longest possible kick, so offline renders
    // never cut off the last one whatever the settings (and however they are automated).
    double getTailLengthSeconds() const override;

    // Hosts see only the factory presets as programs, so the program list stays the same whatever user
    // presets exist. While a user preset is loaded, the current program reads as 0.
    int getNumPrograms() override { return presets.numFactoryPresets(); }
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Message-thread helpers for the editor. Preset changes also tell the host the program changed.
    void loadPreset (int index);
    void nextPreset();
    void previousPreset();
    void requestAudition() { auditionRequested.store (true); }
    uint32_t getHitCount() const { return hitCount.load(); }     // every kick: MIDI notes and auditions
    uint32_t getMidiNoteCount() const { return midiNoteCount.load(); } // note-ons from the host only
    kicker::KickParams currentParams() const { return parameters.read(); }

    juce::AudioProcessorValueTreeState state;
    kicker::PresetManager presets { state };

private:
    std::atomic<bool> auditionRequested { false };
    std::atomic<uint32_t> hitCount { 0 };
    std::atomic<uint32_t> midiNoteCount { 0 };

    kicker::ParameterReader parameters;
    kicker::KickVoice voice;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KickerAudioProcessor)
};
