#include "Onsets.h"

#include <juce_dsp/juce_dsp.h>

namespace chopper
{
namespace
{
constexpr float silence = 1.0e-4f;     // quieter audio has no onsets
constexpr float compression = 100.0f;  // log(1 + c * magnitude): quiet hits count as well as loud ones
constexpr float thresholdOffset = 0.07f;
constexpr double maxFluxHz = 16000.0;
constexpr double thresholdSeconds = 0.1;  // the adaptive threshold averages flux over this either side
constexpr double peakSeconds = 0.03;      // a peak is the largest flux within this either side
constexpr double blockSeconds = 0.0005;   // resolution for finding where an attack starts
constexpr int blocksBefore = 24;          // an attack is measured against the loudest block in the 12 ms before
                                          // it, longer than a low note's half cycle

// Positive change in log-compressed spectrum from each frame to the next, frames centred every hop samples.
// Each channel's magnitudes are added, rather than the channels mixed first, so hits that cancel in a mix
// (opposite polarity on the two sides) still count. Only bins up to maxFluxHz count, so that hits weigh the same
// at every sample rate.
std::vector<float> spectralFlux (const juce::AudioBuffer<float>& audio, int order, int hop, double sampleRate)
{
    const int size = 1 << order;
    const int length = audio.getNumSamples();
    const int numFrames = length / hop + 1;
    const int bins = juce::jmin (size / 2 + 1, static_cast<int> (maxFluxHz * size / sampleRate) + 1);

    juce::dsp::FFT fft (order);
    std::vector<float> window (static_cast<size_t> (size));
    juce::dsp::WindowingFunction<float>::fillWindowingTables (window.data(), static_cast<size_t> (size),
                                                              juce::dsp::WindowingFunction<float>::hann, false);

    std::vector<float> data (static_cast<size_t> (2 * size));
    std::vector<float> magnitudes (static_cast<size_t> (bins));
    std::vector<float> previous (static_cast<size_t> (bins), 0.0f);
    std::vector<float> flux (static_cast<size_t> (numFrames), 0.0f);

    for (int frame = 0; frame < numFrames; ++frame)
    {
        const int start = frame * hop - size / 2;
        std::fill (magnitudes.begin(), magnitudes.end(), 0.0f);
        for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        {
            const float* samples = audio.getReadPointer (channel);
            std::fill (data.begin(), data.end(), 0.0f);
            for (int i = 0; i < size; ++i)
                if (juce::isPositiveAndBelow (start + i, length))
                    data[static_cast<size_t> (i)] = samples[start + i] * window[static_cast<size_t> (i)];

            fft.performFrequencyOnlyForwardTransform (data.data(), true);
            for (int bin = 0; bin < bins; ++bin)
                magnitudes[static_cast<size_t> (bin)] += data[static_cast<size_t> (bin)] / static_cast<float> (audio.getNumChannels());
        }

        float sum = 0.0f;
        for (int bin = 0; bin < bins; ++bin)
        {
            const float magnitude = std::log1p (compression * magnitudes[static_cast<size_t> (bin)]);
            sum += juce::jmax (0.0f, magnitude - previous[static_cast<size_t> (bin)]);
            previous[static_cast<size_t> (bin)] = magnitude;
        }
        flux[static_cast<size_t> (frame)] = sum;
    }
    return flux;
}

// Finds where a hit's attack begins near a detected frame: the short block whose energy (over all channels)
// rises most over the blocks just before it.
int refineOnset (const juce::AudioBuffer<float>& audio, int searchStart, int searchEnd, int blockLength)
{
    const int length = audio.getNumSamples();
    searchStart = juce::jlimit (0, length - 1, searchStart);
    searchEnd = juce::jlimit (searchStart + 1, length, searchEnd);

    const auto energy = [&] (int start)
    {
        float sum = 1.0e-10f;
        for (int channel = 0; channel < audio.getNumChannels(); ++channel)
            for (int i = juce::jmax (0, start); i < juce::jmin (length, start + blockLength); ++i)
                sum += audio.getSample (channel, i) * audio.getSample (channel, i);
        return sum;
    };

    int best = searchStart;
    float bestRise = -1.0e30f;
    for (int start = searchStart; start < searchEnd; start += blockLength)
    {
        float before = 0.0f;
        for (int back = 1; back <= blocksBefore; ++back)
            before = juce::jmax (before, energy (start - back * blockLength));
        const float rise = std::log (energy (start)) - std::log (before > 0.0f ? before : 1.0e-10f);
        if (rise > bestRise)
        {
            bestRise = rise;
            best = start;
        }
    }
    return best;
}
}

std::vector<double> detectOnsets (const juce::AudioBuffer<float>& audio, double sampleRate)
{
    if (audio.getNumSamples() == 0 || audio.getNumChannels() == 0 || sampleRate <= 0.0)
        return {};

    if (audio.getMagnitude (0, audio.getNumSamples()) < silence)
        return {};

    // About 23 ms frames (1024 samples at 44.1 kHz), four hops per frame.
    const int order = juce::jlimit (8, 14, juce::roundToInt (std::log2 (sampleRate * 1024.0 / 44100.0)));
    const int size = 1 << order;
    const int hop = size / 4;
    auto flux = spectralFlux (audio, order, hop, sampleRate);

    const float largest = *std::max_element (flux.begin(), flux.end());
    if (largest <= 0.0f)
        return {};
    for (auto& value : flux)
        value /= largest;

    const int numFrames = static_cast<int> (flux.size());
    const int thresholdFrames = juce::jmax (3, juce::roundToInt (thresholdSeconds * sampleRate / hop));
    const int peakFrames = juce::jmax (1, juce::roundToInt (peakSeconds * sampleRate / hop));
    const int blockLength = juce::jmax (1, juce::roundToInt (blockSeconds * sampleRate));
    const auto minGap = static_cast<int> (minOnsetGapSeconds * sampleRate);

    std::vector<double> onsets;
    int lastOnset = -minGap;
    // Frames running past the end see the audio stop, which isn't a hit.
    const int lastFrame = juce::jmax (0, (audio.getNumSamples() - size / 2) / hop);
    for (int frame = 0; frame <= juce::jmin (lastFrame, numFrames - 1); ++frame)
    {
        const float value = flux[static_cast<size_t> (frame)];

        float sum = 0.0f;
        int count = 0;
        bool isPeak = true;
        for (int other = juce::jmax (0, frame - thresholdFrames); other <= juce::jmin (numFrames - 1, frame + thresholdFrames); ++other)
        {
            sum += flux[static_cast<size_t> (other)];
            ++count;
            if (std::abs (other - frame) <= peakFrames && other != frame)
            {
                const float otherValue = flux[static_cast<size_t> (other)];
                // Ties go to the earlier frame.
                if (otherValue > value || (juce::exactlyEqual (otherValue, value) && other < frame))
                    isPeak = false;
            }
        }
        if (! isPeak || value < sum / static_cast<float> (count) + thresholdOffset)
            continue;

        // The flux peaks when the hit enters the frame, half a frame before its centre, give or take a hop.
        const int centre = frame * hop;
        const int onset = refineOnset (audio, centre - size / 2 - hop, centre + size, blockLength);
        if (onset - lastOnset < minGap)
            continue;
        onsets.push_back (onset / sampleRate);
        lastOnset = onset;
    }
    return onsets;
}
}
