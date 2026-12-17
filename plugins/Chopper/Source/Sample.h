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

// Min and max of a sample's audio (all channels together) over blocks of 16, 64, 256, 1024 and 4096 samples, so
// the waveform can be drawn quickly at any zoom. Built on the loader thread with the sample.
class PeakCache
{
public:
    static constexpr int firstBlockSize = 16;
    static constexpr int blockSizeFactor = 4;
    static constexpr int numLevels = 5;

    PeakCache() = default;
    explicit PeakCache (const juce::AudioBuffer<float>&);

    struct Level
    {
        int blockSize = 0;
        std::vector<float> lows, highs; // per block; the last block may be short
    };
    const std::vector<Level>& getLevels() const { return levels; }

    // Min and max of samples [start, end) of the audio this was built from, which must be passed in again for the
    // ends that don't fill a block. Uses the coarsest level that fits, so the cost doesn't grow with the range.
    juce::Range<float> getRange (const juce::AudioBuffer<float>&, int start, int end) const;

private:
    void accumulate (const juce::AudioBuffer<float>&, int level, int start, int end, float& low, float& high) const;
    std::vector<Level> levels;
};

// One loaded sample: the audio as it came from the file, a copy resampled to the host's rate for playback, and
// the onsets (beats) found in it.
struct Sample
{
    juce::String fileName;
    double originalSampleRate = 44100.0;
    juce::AudioBuffer<float> original;
    double playbackSampleRate = 44100.0;
    juce::AudioBuffer<float> playback;
    std::vector<double> onsets; // seconds from the start, in order; worked out on load, not saved
    PeakCache peaks;            // of original

    double lengthSeconds() const { return original.getNumSamples() / originalSampleRate; }
};

// WAV, AIFF and FLAC everywhere; on macOS also MP3 and Apple Lossless (.m4a, .caf) through Core Audio.
void registerSampleFormats (juce::AudioFormatManager&);
bool isSupportedSampleFile (const juce::File&);

// Reads a file into a Sample resampled to playbackSampleRate. On failure, the message says why, for the user.
std::variant<std::shared_ptr<const Sample>, juce::String> readSampleFile (const juce::File&,
                                                                         juce::AudioFormatManager&,
                                                                         double playbackSampleRate);

// Builds a Sample from audio already in memory: checks the channel count and length, resamples and finds the
// onsets.
std::variant<std::shared_ptr<const Sample>, juce::String> makeSample (const juce::String& fileName,
                                                                     juce::AudioBuffer<float> original,
                                                                     double originalSampleRate,
                                                                     double playbackSampleRate);

// Resamples every channel from one rate to another. The length scales with the rate ratio, rounded.
juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>&, double fromRate, double toRate);

// Lossless 24-bit FLAC, for keeping the sample inside the plug-in's state. The stream is always written at
// flacContainerRate, which every FLAC encoder setting accepts; the sample's real rate is stored beside it.
inline constexpr double flacContainerRate = 48000.0;
juce::MemoryBlock encodeFlac (const juce::AudioBuffer<float>&);
// Fails, before allocating the audio, on anything but 1 or 2 channels of 1 to maxSamples samples.
bool decodeFlac (const juce::MemoryBlock&, juce::AudioBuffer<float>& out, int maxSamples);

// The most audio a sample can hold: 10 s at the highest supported rate.
inline constexpr int maxSampleLength = static_cast<int> (maxSampleSeconds * maxSampleRate);
// Generous upper bound for one sample's FLAC data (two channels of 24-bit audio, uncompressed, plus headers).
inline constexpr size_t maxFlacBytes = static_cast<size_t> (maxSampleLength) * 2 * 3 + (1 << 20);

// MemoryBlock::fromBase64Encoding, but refuses a declared size that is over maxBytes or more than the encoded
// text can hold, instead of allocating it.
bool fromBoundedBase64 (const juce::String&, juce::MemoryBlock& out, size_t maxBytes);
}
