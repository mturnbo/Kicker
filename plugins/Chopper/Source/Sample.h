#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <memory>
#include <variant>

namespace chopper
{
inline constexpr double maxSampleSeconds = 10.0;
// Sample rates outside this range are refused, so a corrupt file or state can't ask for a huge buffer.
inline constexpr double minSampleRate = 8000.0;
inline constexpr double maxSampleRate = 384000.0;
bool isSupportedSampleRate (double rate);

// One loaded sample: the audio as it came from the file, and a copy resampled to the host's rate for playback.
struct Sample
{
    juce::String fileName;
    double originalSampleRate = 44100.0;
    juce::AudioBuffer<float> original;
    double playbackSampleRate = 44100.0;
    juce::AudioBuffer<float> playback;

    double lengthSeconds() const { return original.getNumSamples() / originalSampleRate; }
};

// WAV, AIFF and FLAC everywhere; on macOS also MP3 and Apple Lossless (.m4a, .caf) through Core Audio.
void registerSampleFormats (juce::AudioFormatManager&);
bool isSupportedSampleFile (const juce::File&);

// Reads a file into a Sample resampled to playbackSampleRate. On failure, the message says why, for the user.
std::variant<std::shared_ptr<const Sample>, juce::String> readSampleFile (const juce::File&,
                                                                         juce::AudioFormatManager&,
                                                                         double playbackSampleRate);

// Builds a Sample from audio already in memory: checks the channel count and length and resamples.
std::variant<std::shared_ptr<const Sample>, juce::String> makeSample (const juce::String& fileName,
                                                                     juce::AudioBuffer<float> original,
                                                                     double originalSampleRate,
                                                                     double playbackSampleRate);

// Resamples every channel from one rate to another. The length scales with the rate ratio, rounded.
juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>&, double fromRate, double toRate);

// Lossless 24-bit FLAC, for keeping the sample inside the plug-in's state.
juce::MemoryBlock encodeFlac (const juce::AudioBuffer<float>&, double sampleRate);
bool decodeFlac (const juce::MemoryBlock&, juce::AudioBuffer<float>& out, double& sampleRate);
}
