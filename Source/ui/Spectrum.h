#pragma once

#include <juce_core/juce_core.h>

#include <vector>

#include "Parameters.h"

namespace kicker::ui
{
struct Spectrum
{
    std::vector<float> magnitudes; // linear, one per FFT bin from 0 Hz up to Nyquist
    double binHz = 0.0;
};

// Magnitude spectrum of a rendered kick. The window is flat at the start, so the click and the
// start of the pitch sweep keep their full weight, and tapers to zero over the last quarter.
// The FFT grows (2^15 to 2^18 samples) to cover the whole signal, so a long tail is included.
Spectrum computeSpectrum (const std::vector<float>& signal, double sampleRate);

// Strongest frequency between 20 and maxHz, refined with parabolic interpolation; 0 if silent.
double fundamentalHz (const Spectrum& spectrum, double maxHz = 200.0);

// The pitch the kick settles on once the pitch sweep has died away, measured from the part of the render
// after about four sweep time constants (between 50 and 400 ms). The peak of the whole kick's spectrum sits
// above Tune because the sweep spends its energy there. Falls back to the whole render if the tail is more than 60 dB down, as with a
// short Decay and a slow sweep; the reading then sits between Tune and the start of the sweep.
double settledFundamentalHz (const std::vector<float>& signal, double sampleRate, const KickParams& params);

// Nearest note name with octave, using A4 = 440 Hz and C4 = middle C (55 Hz -> "A1").
juce::String noteName (double hz);
}
