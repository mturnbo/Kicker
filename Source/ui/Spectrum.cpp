#include "ui/Spectrum.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>

namespace kicker::ui
{
namespace
{
constexpr int minFftOrder = 15; // 683 ms at 48 kHz: covers the 600 ms preview
constexpr int maxFftOrder = 18; // 5.5 s at 48 kHz: covers the longest tail preview (3.5 s)
constexpr double taperFraction = 0.25;

const juce::dsp::FFT& fftForOrder (int order)
{
    static const juce::dsp::FFT ffts[] { juce::dsp::FFT (15), juce::dsp::FFT (16), juce::dsp::FFT (17), juce::dsp::FFT (18) };
    return ffts[order - minFftOrder];
}
}

Spectrum computeSpectrum (const std::vector<float>& signal, double sampleRate)
{
    // The smallest FFT that holds the whole signal, so a long tail is analysed to its end.
    int fftOrder = minFftOrder;
    while (fftOrder < maxFftOrder && (1u << fftOrder) < signal.size())
        ++fftOrder;
    const int fftSize = 1 << fftOrder;
    const auto& fft = fftForOrder (fftOrder);

    const int length = std::min (static_cast<int> (signal.size()), fftSize);
    std::vector<float> data (2 * static_cast<size_t> (fftSize), 0.0f);

    const int taperStart = static_cast<int> (length * (1.0 - taperFraction));
    const int taperLength = length - taperStart;
    for (int i = 0; i < length; ++i)
    {
        float gain = 1.0f;
        if (i >= taperStart && taperLength > 0)
            gain = 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * static_cast<float> (i - taperStart) / static_cast<float> (taperLength)));
        data[static_cast<size_t> (i)] = signal[static_cast<size_t> (i)] * gain;
    }

    fft.performFrequencyOnlyForwardTransform (data.data(), true);

    Spectrum spectrum;
    spectrum.magnitudes.assign (data.begin(), data.begin() + fftSize / 2 + 1);
    spectrum.binHz = sampleRate / fftSize;
    return spectrum;
}

double fundamentalHz (const Spectrum& spectrum, double maxHz)
{
    if (spectrum.binHz <= 0.0 || spectrum.magnitudes.size() < 3)
        return 0.0;

    const auto lastBin = std::min (spectrum.magnitudes.size() - 2, static_cast<size_t> (maxHz / spectrum.binHz));
    size_t best = 0;
    for (auto bin = std::max<size_t> (1, static_cast<size_t> (20.0 / spectrum.binHz)); bin <= lastBin; ++bin)
        if (best == 0 || spectrum.magnitudes[bin] > spectrum.magnitudes[best])
            best = bin;

    if (best == 0 || spectrum.magnitudes[best] <= 0.0f)
        return 0.0;

    // Parabolic interpolation on log magnitudes of the peak bin and its neighbours.
    const auto logMagnitude = [&] (size_t bin) { return std::log (std::max (spectrum.magnitudes[bin], 1.0e-12f)); };
    const double left = logMagnitude (best - 1);
    const double centre = logMagnitude (best);
    const double right = logMagnitude (best + 1);
    const double denominator = left - 2.0 * centre + right;
    const double offset = std::abs (denominator) > 1.0e-12 ? 0.5 * (left - right) / denominator : 0.0;
    return (static_cast<double> (best) + juce::jlimit (-0.5, 0.5, offset)) * spectrum.binHz;
}

double settledFundamentalHz (const std::vector<float>& signal, double sampleRate, const KickParams& params)
{
    const double settleSeconds = juce::jlimit (0.05, 0.4, 4.0 * params.sweepTimeMs / 1000.0);
    const auto start = static_cast<size_t> (settleSeconds * sampleRate);

    if (start < signal.size())
    {
        const auto peakOf = [] (auto begin, auto end)
        {
            float peak = 0.0f;
            for (auto it = begin; it != end; ++it)
                peak = std::max (peak, std::abs (*it));
            return peak;
        };

        // A tail more than 60 dB down is numerical residue, not something you hear.
        const auto tailBegin = signal.begin() + static_cast<std::ptrdiff_t> (start);
        if (peakOf (tailBegin, signal.end()) > 0.001f * peakOf (signal.begin(), signal.end()))
        {
            const std::vector<float> tail (tailBegin, signal.end());
            if (const double hz = fundamentalHz (computeSpectrum (tail, sampleRate)); hz > 0.0)
                return hz;
        }
    }

    return fundamentalHz (computeSpectrum (signal, sampleRate));
}

juce::String noteName (double hz)
{
    if (hz <= 0.0)
        return {};

    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int midiNote = juce::roundToInt (69.0 + 12.0 * std::log2 (hz / 440.0));
    const int octave = static_cast<int> (std::floor (midiNote / 12.0)) - 1;
    return juce::String (names[((midiNote % 12) + 12) % 12]) + juce::String (octave);
}
}
