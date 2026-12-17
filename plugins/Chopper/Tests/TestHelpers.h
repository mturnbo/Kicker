#pragma once

#include <cmath>

#include "PluginProcessor.h"

namespace testing
{
// An empty folder, removed with everything in it at the end of the test.
struct TemporaryFolder
{
    juce::File directory = juce::File::getSpecialLocation (juce::File::tempDirectory)
                               .getNonexistentChildFile ("ChopperTest", "", false);
    TemporaryFolder() { directory.createDirectory(); }
    ~TemporaryFolder() { directory.deleteRecursively(); }
};

// A decaying sine with a little noise.
inline juce::AudioBuffer<float> makeSignal (int channels, int numSamples, double sampleRate, double frequency = 220.0)
{
    juce::AudioBuffer<float> buffer (channels, numSamples);
    juce::Random random (42);
    for (int channel = 0; channel < channels; ++channel)
        for (int i = 0; i < numSamples; ++i)
        {
            const double t = i / sampleRate;
            const double value = 0.6 * std::sin (2.0 * juce::MathConstants<double>::pi * frequency * t + channel)
                                     * std::exp (-t * 0.5)
                               + 0.01 * (random.nextDouble() - 0.5);
            buffer.setSample (channel, i, static_cast<float> (value));
        }
    return buffer;
}

// A drum-like loop: a short decaying noise burst on every hit time.
inline juce::AudioBuffer<float> clickLoop (const std::vector<double>& times, double seconds, double rate)
{
    juce::Random random (11);
    juce::AudioBuffer<float> audio (1, static_cast<int> (seconds * rate));
    audio.clear();
    for (const auto time : times)
    {
        const auto start = static_cast<int> (std::llround (time * rate));
        for (int i = 0; start + i < audio.getNumSamples() && i < static_cast<int> (0.1 * rate); ++i)
            audio.addSample (0, start + i, 0.7f * std::exp (-static_cast<float> (i / rate) / 0.03f) * (random.nextFloat() * 2.0f - 1.0f));
    }
    return audio;
}

// Writes audio to a file in the format its extension names (wav, flac or aiff).
inline juce::File writeAudioFile (const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate, int bits = 16)
{
    std::unique_ptr<juce::AudioFormat> format;
    if (file.hasFileExtension ("wav"))
        format = std::make_unique<juce::WavAudioFormat>();
    else if (file.hasFileExtension ("flac"))
        format = std::make_unique<juce::FlacAudioFormat>();
    else
        format = std::make_unique<juce::AiffAudioFormat>();

    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
    const auto options = juce::AudioFormatWriterOptions()
                             .withSampleRate (sampleRate)
                             .withNumChannels (audio.getNumChannels())
                             .withBitsPerSample (bits);
    auto writer = format->createWriterFor (stream, options);
    jassert (writer != nullptr);
    writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    return file;
}

// Reads a file back with a plain reader, as a reference for what a loaded sample should hold.
inline juce::AudioBuffer<float> readAudioFile (const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    jassert (reader != nullptr);
    juce::AudioBuffer<float> audio (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));
    reader->read (&audio, 0, audio.getNumSamples(), 0, true, true);
    return audio;
}

// Converts a WAV to Apple Lossless with macOS's afconvert: an .m4a or a .caf, as the output's extension says.
// Returns a non-existent file if the conversion failed.
inline juce::File convertToAppleLossless (const juce::File& wav, const juce::File& output)
{
    const auto container = output.hasFileExtension ("caf") ? "caff" : "m4af";
    juce::ChildProcess process;
    if (! process.start (juce::StringArray { "/usr/bin/afconvert", "-f", container, "-d", "alac",
                                             wav.getFullPathName(), output.getFullPathName() }))
        return {};
    process.waitForProcessToFinish (30000);
    return process.getExitCode() == 0 ? output : juce::File();
}

inline bool buffersEqual (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples())
        return false;
    for (int channel = 0; channel < a.getNumChannels(); ++channel)
        for (int i = 0; i < a.getNumSamples(); ++i)
            if (! juce::exactlyEqual (a.getSample (channel, i), b.getSample (channel, i)))
                return false;
    return true;
}

// Waits for the processor's loader thread to finish, for up to five seconds.
inline bool waitForLoad (const ChopperAudioProcessor& processor)
{
    for (int i = 0; i < 500 && processor.isLoading(); ++i)
        juce::Thread::sleep (10);
    return ! processor.isLoading();
}
}
