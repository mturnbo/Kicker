#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

namespace chopper
{
// Hits closer together than this count as one.
inline constexpr double minOnsetGapSeconds = 0.05;

// Finds the onsets (drum hits and other attacks) in some audio, in seconds from its start, in order.
// Spectral flux with an adaptive threshold finds each hit to within one analysis hop; the time is then
// refined on the waveform to where the attack begins. Slow: call it off the audio thread.
std::vector<double> detectOnsets (const juce::AudioBuffer<float>&, double sampleRate);
}
