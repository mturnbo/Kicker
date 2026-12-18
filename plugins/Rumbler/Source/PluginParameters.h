#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "dsp/Params.h"

namespace rumbler
{
// Host parameter IDs. These are saved in Live sets and automation: never rename them.
namespace paramIds
{
// Squelch
inline constexpr auto sqWave = "sqWave";
inline constexpr auto sqTune = "sqTune";
inline constexpr auto sqCutoff = "sqCutoff";
inline constexpr auto sqResonance = "sqResonance";
inline constexpr auto sqEnvMod = "sqEnvMod";
inline constexpr auto sqDecay = "sqDecay";
inline constexpr auto sqAccent = "sqAccent";
inline constexpr auto sqAmpDecay = "sqAmpDecay";
inline constexpr auto sqLevel = "sqLevel";
inline constexpr auto sqMute = "sqMute";

// Body
inline constexpr auto bdOsc1Wave = "bdOsc1Wave";
inline constexpr auto bdOsc2Wave = "bdOsc2Wave";
inline constexpr auto bdOsc2Semi = "bdOsc2Semi";
inline constexpr auto bdOsc2Fine = "bdOsc2Fine";
inline constexpr auto bdOscMix = "bdOscMix";
inline constexpr auto bdPulseWidth = "bdPulseWidth";
inline constexpr auto bdFilterType = "bdFilterType";
inline constexpr auto bdCutoff = "bdCutoff";
inline constexpr auto bdResonance = "bdResonance";
inline constexpr auto bdEnvAmount = "bdEnvAmount";
inline constexpr auto bdFilterAttack = "bdFilterAttack";
inline constexpr auto bdFilterDecay = "bdFilterDecay";
inline constexpr auto bdFilterSustain = "bdFilterSustain";
inline constexpr auto bdFilterRelease = "bdFilterRelease";
inline constexpr auto bdAmpAttack = "bdAmpAttack";
inline constexpr auto bdAmpDecay = "bdAmpDecay";
inline constexpr auto bdAmpSustain = "bdAmpSustain";
inline constexpr auto bdAmpRelease = "bdAmpRelease";
inline constexpr auto bdLevel = "bdLevel";
inline constexpr auto bdMute = "bdMute";

// Sub
inline constexpr auto subWave = "subWave";
inline constexpr auto subOctave = "subOctave";
inline constexpr auto subAttack = "subAttack";
inline constexpr auto subDecay = "subDecay";
inline constexpr auto subSustain = "subSustain";
inline constexpr auto subRelease = "subRelease";
inline constexpr auto subDrive = "subDrive";
inline constexpr auto subLowCut = "subLowCut";
inline constexpr auto subLevel = "subLevel";
inline constexpr auto subMute = "subMute";

// Voice and output
inline constexpr auto glide = "glide";
inline constexpr auto glideMode = "glideMode";
inline constexpr auto accentThreshold = "accentThreshold";
inline constexpr auto bendRange = "bendRange";
inline constexpr auto velocity = "velocity";
inline constexpr auto outputLevel = "outputLevel";
inline constexpr auto modWheelTarget = "modWheelTarget";

// Drive
inline constexpr auto driveAmount = "driveAmount";
inline constexpr auto driveTone = "driveTone";
inline constexpr auto driveMix = "driveMix";
inline constexpr auto driveSubThru = "driveSubThru";

// LFO
inline constexpr auto lfoWave = "lfoWave";
inline constexpr auto lfoRate = "lfoRate";
inline constexpr auto lfoSync = "lfoSync";
inline constexpr auto lfoDivision = "lfoDivision";
inline constexpr auto lfoRetrigger = "lfoRetrigger";
inline constexpr auto lfoDepth = "lfoDepth";
inline constexpr auto lfoTarget = "lfoTarget";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// The LFO Division choices, in lfoDivisionBeats order.
juce::StringArray lfoDivisionNames();

// Raw atomic pointers into the value tree, looked up once so the audio thread only does atomic loads.
class ParameterReader
{
public:
    explicit ParameterReader (juce::AudioProcessorValueTreeState& state);
    RumblerParams read() const;

private:
    struct Adsr
    {
        std::atomic<float>* attack;
        std::atomic<float>* decay;
        std::atomic<float>* sustain;
        std::atomic<float>* release;
        AdsrParams read() const;
    };

    std::atomic<float>* sqWave;
    std::atomic<float>* sqTune;
    std::atomic<float>* sqCutoff;
    std::atomic<float>* sqResonance;
    std::atomic<float>* sqEnvMod;
    std::atomic<float>* sqDecay;
    std::atomic<float>* sqAccent;
    std::atomic<float>* sqAmpDecay;
    std::atomic<float>* sqLevel;
    std::atomic<float>* sqMute;

    std::atomic<float>* bdOsc1Wave;
    std::atomic<float>* bdOsc2Wave;
    std::atomic<float>* bdOsc2Semi;
    std::atomic<float>* bdOsc2Fine;
    std::atomic<float>* bdOscMix;
    std::atomic<float>* bdPulseWidth;
    std::atomic<float>* bdFilterType;
    std::atomic<float>* bdCutoff;
    std::atomic<float>* bdResonance;
    std::atomic<float>* bdEnvAmount;
    Adsr bdFilterEnv;
    Adsr bdAmpEnv;
    std::atomic<float>* bdLevel;
    std::atomic<float>* bdMute;

    std::atomic<float>* subWave;
    std::atomic<float>* subOctave;
    Adsr subEnv;
    std::atomic<float>* subDrive;
    std::atomic<float>* subLowCut;
    std::atomic<float>* subLevel;
    std::atomic<float>* subMute;

    std::atomic<float>* glide;
    std::atomic<float>* glideMode;
    std::atomic<float>* accentThreshold;
    std::atomic<float>* bendRange;
    std::atomic<float>* velocity;
    std::atomic<float>* outputLevel;
    std::atomic<float>* modWheelTarget;

    std::atomic<float>* driveAmount;
    std::atomic<float>* driveTone;
    std::atomic<float>* driveMix;
    std::atomic<float>* driveSubThru;

    std::atomic<float>* lfoWave;
    std::atomic<float>* lfoRate;
    std::atomic<float>* lfoSync;
    std::atomic<float>* lfoDivision;
    std::atomic<float>* lfoRetrigger;
    std::atomic<float>* lfoDepth;
    std::atomic<float>* lfoTarget;
};
}
