#include "Sample.h"
#include "Onsets.h"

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
    sample->onsets = detectOnsets (original, originalSampleRate);
    sample->peaks = PeakCache (original);
    sample->original = std::move (original);
    return std::shared_ptr<const Sample> (std::move (sample));
}

PeakCache::PeakCache (const juce::AudioBuffer<float>& audio)
{
    const int numSamples = audio.getNumSamples();
    for (int level = 0; level < numLevels; ++level)
    {
        Level next;
        next.blockSize = level == 0 ? firstBlockSize : levels.back().blockSize * blockSizeFactor;
        const int numBlocks = (numSamples + next.blockSize - 1) / next.blockSize;
        next.lows.resize (static_cast<size_t> (numBlocks));
        next.highs.resize (static_cast<size_t> (numBlocks));
        for (int block = 0; block < numBlocks; ++block)
        {
            const int start = block * next.blockSize;
            const int end = juce::jmin (numSamples, start + next.blockSize);
            // The first level reads the audio; each later one combines four blocks of the level before it.
            float low = std::numeric_limits<float>::max();
            float high = std::numeric_limits<float>::lowest();
            accumulate (audio, level - 1, start, end, low, high);
            next.lows[static_cast<size_t> (block)] = low;
            next.highs[static_cast<size_t> (block)] = high;
        }
        levels.push_back (std::move (next));
    }
}

juce::Range<float> PeakCache::getRange (const juce::AudioBuffer<float>& audio, int start, int end) const
{
    start = juce::jlimit (0, audio.getNumSamples(), start);
    end = juce::jlimit (start, audio.getNumSamples(), end);
    if (end == start)
        return {};
    int level = static_cast<int> (levels.size()) - 1;
    while (level >= 0 && levels[static_cast<size_t> (level)].blockSize > end - start)
        --level;
    float low = std::numeric_limits<float>::max();
    float high = std::numeric_limits<float>::lowest();
    accumulate (audio, level, start, end, low, high);
    return { low, high };
}

// Widens low and high to take in samples [start, end). Level -1 is the audio itself. Whole blocks come from the
// level; the ends that don't fill one come from the level below.
void PeakCache::accumulate (const juce::AudioBuffer<float>& audio, int level, int start, int end, float& low, float& high) const
{
    if (end <= start)
        return;

    if (level < 0)
    {
        for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        {
            const auto range = juce::FloatVectorOperations::findMinAndMax (audio.getReadPointer (channel, start), end - start);
            low = juce::jmin (low, range.getStart());
            high = juce::jmax (high, range.getEnd());
        }
        return;
    }

    const auto& current = levels[static_cast<size_t> (level)];
    const int firstBlock = (start + current.blockSize - 1) / current.blockSize;
    // A block ending at the audio's end counts as whole, though it may be short.
    const int lastBlock = end == audio.getNumSamples() ? static_cast<int> (current.lows.size()) : end / current.blockSize;
    if (firstBlock >= lastBlock)
    {
        accumulate (audio, level - 1, start, end, low, high);
        return;
    }

    for (int block = firstBlock; block < lastBlock; ++block)
    {
        low = juce::jmin (low, current.lows[static_cast<size_t> (block)]);
        high = juce::jmax (high, current.highs[static_cast<size_t> (block)]);
    }
    accumulate (audio, level - 1, start, firstBlock * current.blockSize, low, high);
    accumulate (audio, level - 1, juce::jmin (end, lastBlock * current.blockSize), end, low, high);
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

juce::MemoryBlock encodeFlac (const juce::AudioBuffer<float>& audio)
{
    juce::MemoryBlock block;
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (block, false);
    const auto options = juce::AudioFormatWriterOptions()
                             .withSampleRate (flacContainerRate)
                             .withNumChannels (audio.getNumChannels())
                             .withBitsPerSample (24);
    auto writer = flac.createWriterFor (stream, options);
    jassert (writer != nullptr);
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

bool decodeFlac (const juce::MemoryBlock& block, juce::AudioBuffer<float>& out, int maxSamples)
{
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> reader (
        flac.createReaderFor (new juce::MemoryInputStream (block, false), true));
    // The block comes from a saved state, which may be corrupt: check it before allocating anything.
    if (reader == nullptr || reader->numChannels < 1 || reader->numChannels > 2
        || reader->lengthInSamples <= 0 || reader->lengthInSamples > maxSamples)
        return false;

    out.setSize (static_cast<int> (reader->numChannels), static_cast<int> (reader->lengthInSamples));
    return reader->read (&out, 0, out.getNumSamples(), 0, true, true);
}

bool fromBoundedBase64 (const juce::String& text, juce::MemoryBlock& out, size_t maxBytes)
{
    // JUCE's format is "<number of bytes>.<base64 characters>".
    const int dot = text.indexOfChar ('.');
    if (dot <= 0 || dot > 12)
        return false;
    const auto sizeText = text.substring (0, dot);
    if (! sizeText.containsOnly ("0123456789"))
        return false;

    const auto declared = static_cast<size_t> (sizeText.getLargeIntValue());
    const auto encodedChars = static_cast<size_t> (text.length() - dot - 1);
    if (declared == 0 || declared > maxBytes || declared > (encodedChars * 6 + 7) / 8)
        return false;

    return out.fromBase64Encoding (text);
}
}
