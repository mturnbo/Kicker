#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Parameters.h"

namespace kicker
{
// Host parameter IDs. These are saved in Live sets and automation: never rename them.
namespace paramIds
{
inline constexpr auto tune = "tune";
inline constexpr auto shape = "shape";
inline constexpr auto decay = "decay";
inline constexpr auto sweep = "sweep";
inline constexpr auto sweepTime = "sweepTime";
inline constexpr auto clickLevel = "clickLevel";
inline constexpr auto clickTone = "clickTone";
inline constexpr auto clickLength = "clickLength";
inline constexpr auto drive = "drive";
inline constexpr auto driveMode = "driveMode";
inline constexpr auto tone = "tone";
inline constexpr auto level = "level";
inline constexpr auto velSens = "velSens";
inline constexpr auto hold = "hold";
inline constexpr auto tailLevel = "tailLevel";
inline constexpr auto tailDecay = "tailDecay";
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Raw atomic pointers into the value tree, looked up once so the audio thread only does atomic loads.
class ParameterReader
{
public:
    explicit ParameterReader (juce::AudioProcessorValueTreeState& state);
    KickParams read() const;

private:
    std::atomic<float>* tune;
    std::atomic<float>* shape;
    std::atomic<float>* decay;
    std::atomic<float>* sweep;
    std::atomic<float>* sweepTime;
    std::atomic<float>* clickLevel;
    std::atomic<float>* clickTone;
    std::atomic<float>* clickLength;
    std::atomic<float>* drive;
    std::atomic<float>* driveMode;
    std::atomic<float>* tone;
    std::atomic<float>* level;
    std::atomic<float>* velSens;
    std::atomic<float>* hold;
    std::atomic<float>* tailLevel;
    std::atomic<float>* tailDecay;
};
}
