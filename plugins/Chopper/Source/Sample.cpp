#include "Sample.h"

#include <array>
#include <cmath>
#include <vector>

namespace chopper
{
namespace
{
juce::String formatSeconds (double seconds)
{
    return juce::String (seconds, 1) + " s";
}
}

void registerSampleFormats (juce::AudioFormatManager& formats)
{
    // registerBasicFormats adds FLAC everywhere and Core Audio on macOS, which decodes MP3 and Apple Lossless.
    formats.registerBasicFormats();
}

bool isSupportedSampleRate (double rate)
{
    return std::isfinite (rate) && rate >= minSampleRate && rate <= maxSampleRate;
}

bool isSupportedSampleFile (const juce::File& file)
{
    return file.hasFileExtension ("wav;aif;aiff;mp3;flac;m4a;caf");
}

std::variant<std::shared_ptr<const Sample>, juce::String> readSampleFile (const juce::File& file,
                                                                         juce::AudioFormatManager& formats,
                                                                         double playbackSampleRate)
{
    const auto name = file.getFileName();
    if (! file.existsAsFile())
        return "Couldn't find " + name + ".";
    if (! isSupportedSampleFile (file))
        return "Couldn't open " + name + ". Chopper takes WAV, AIFF, MP3, FLAC or Apple Lossless files.";

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
        return "Couldn't read " + name + ". Chopper takes WAV, AIFF, MP3, FLAC or Apple Lossless files.";
    if (! isSupportedSampleRate (reader->sampleRate))
        return name + " has an unsupported sample rate.";

    // Check the length before reading, so a long file is refused without decoding it.
    const double seconds = static_cast<double> (reader->lengthInSamples) / reader->sampleRate;
    if (seconds > maxSampleSeconds)
        return name + " is " + formatSeconds (seconds) + " long. Chopper takes samples up to 10 s.";
    if (reader->numChannels < 1 || reader->numChannels > 2)
        return name + " has " + juce::String (reader->numChannels) + " channels. Chopper takes mono or stereo samples.";
    if (reader->lengthInSamples <= 0)
        return name + " is empty.";

    const auto numSamples = static_cast<int> (reader->lengthInSamples);
    juce::AudioBuffer<float> audio (static_cast<int> (reader->numChannels), numSamples);
    if (! reader->read (&audio, 0, numSamples, 0, true, true))
        return "Couldn't read " + name + ".";

    return makeSample (name, std::move (audio), reader->sampleRate, playbackSampleRate);
}

std::variant<std::shared_ptr<const Sample>, juce::String> makeSample (const juce::String& fileName,
                                                                     juce::AudioBuffer<float> original,
                                                                     double originalSampleRate,
                                                                     double playbackSampleRate)
{
    if (original.getNumChannels() < 1 || original.getNumChannels() > 2)
        return fileName + " has " + juce::String (original.getNumChannels()) + " channels. Chopper takes mono or stereo samples.";
    if (! isSupportedSampleRate (originalSampleRate) || ! isSupportedSampleRate (playbackSampleRate))
        return fileName + " has an unsupported sample rate.";
    if (original.getNumSamples() == 0)
        return fileName + " is empty.";
    const double seconds = original.getNumSamples() / originalSampleRate;
    if (seconds > maxSampleSeconds)
        return fileName + " is " + formatSeconds (seconds) + " long. Chopper takes samples up to 10 s.";

    auto sample = std::make_shared<Sample>();
    sample->fileName = fileName;
    sample->originalSampleRate = originalSampleRate;
    sample->playbackSampleRate = playbackSampleRate;
    sample->playback = resample (original, originalSampleRate, playbackSampleRate);
    sample->original = std::move (original);
    return std::shared_ptr<const Sample> (std::move (sample));
}

juce::AudioBuffer<float> resample (const juce::AudioBuffer<float>& source, double fromRate, double toRate)
{
    if (juce::exactlyEqual (fromRate, toRate))
        return source;

    const double speedRatio = fromRate / toRate;
    const int outLength = static_cast<int> (std::lround (source.getNumSamples() / speedRatio));
    // The interpolator's output lags its input by a fixed number of input samples. Feed it that many samples
    // one-for-one first (their output is discarded), so the resampled audio starts exactly at the source's start.
    const int latency = static_cast<int> (juce::LagrangeInterpolator::getBaseLatency());
    const int lead = juce::jmin (latency, source.getNumSamples());

    juce::AudioBuffer<float> out (source.getNumChannels(), outLength);
    std::array<float, 8> discard {};
    for (int channel = 0; channel < source.getNumChannels(); ++channel)
    {
        juce::LagrangeInterpolator interpolator;
        const float* input = source.getReadPointer (channel);
        interpolator.process (1.0, input, discard.data(), lead);
        interpolator.process (speedRatio, input + lead, out.getWritePointer (channel), outLength,
                              source.getNumSamples() - lead, 0);
    }
    return out;
}

juce::MemoryBlock encodeFlac (const juce::AudioBuffer<float>& audio, double sampleRate)
{
    juce::MemoryBlock block;
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (block, false);
    const auto options = juce::AudioFormatWriterOptions()
                             .withSampleRate (sampleRate)
                             .withNumChannels (audio.getNumChannels())
                             .withBitsPerSample (24);
    auto writer = flac.createWriterFor (stream, options);
    if (writer == nullptr)
        return block;

    // Convert to 24-bit here rather than with writeFromAudioSampleBuffer, which scales by 2^31 - 1 and so turns
    // some full-scale values down by one step. Scaling by 2^23 makes any 16- or 24-bit sample read back exactly.
    // The writer takes 32-bit left-justified ints.
    const int numSamples = audio.getNumSamples();
    std::vector<std::vector<int>> ints (static_cast<size_t> (audio.getNumChannels()), std::vector<int> (static_cast<size_t> (numSamples)));
    std::vector<const int*> channels;
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
    {
        auto& dest = ints[static_cast<size_t> (channel)];
        const float* src = audio.getReadPointer (channel);
        for (int i = 0; i < numSamples; ++i)
        {
            const auto value = juce::jlimit (-8388608, 8388607, juce::roundToInt (static_cast<double> (src[i]) * 8388608.0));
            dest[static_cast<size_t> (i)] = static_cast<int> (static_cast<unsigned int> (value) << 8);
        }
        channels.push_back (dest.data());
    }
    channels.push_back (nullptr);

    writer->write (channels.data(), numSamples);
    writer.reset(); // flushes into the block
    return block;
}

bool decodeFlac (const juce::MemoryBlock& block, juce::AudioBuffer<float>& out, double& sampleRate)
{
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> reader (
        flac.createReaderFor (new juce::MemoryInputStream (block, false), true));
    // The block comes from a saved state, which may be corrupt: check it before allocating anything.
    if (reader == nullptr || reader->numChannels < 1 || reader->numChannels > 2 || ! isSupportedSampleRate (reader->sampleRate)
        || reader->lengthInSamples <= 0 || static_cast<double> (reader->lengthInSamples) > maxSampleSeconds * reader->sampleRate)
        return false;

    out.setSize (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));
    sampleRate = reader->sampleRate;
    return reader->read (&out, 0, out.getNumSamples(), 0, true, true);
}
}
