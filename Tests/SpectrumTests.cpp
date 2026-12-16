#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "dsp/KickVoice.h"
#include "ui/Spectrum.h"

namespace
{
using Catch::Matchers::WithinAbs;

constexpr double sampleRate = 48000.0;

std::vector<float> render (const kicker::KickParams& params)
{
    return kicker::renderKick (params, sampleRate, static_cast<int> (sampleRate * 0.6));
}

kicker::ui::Spectrum spectrumOf (const kicker::KickParams& params)
{
    return kicker::ui::computeSpectrum (render (params), sampleRate);
}

kicker::ui::Spectrum spectrumOver (const kicker::KickParams& params, double seconds)
{
    return kicker::ui::computeSpectrum (kicker::renderKick (params, sampleRate, static_cast<int> (sampleRate * seconds)), sampleRate);
}

double settledOf (const kicker::KickParams& params)
{
    return kicker::ui::settledFundamentalHz (render (params), sampleRate, params);
}

// Share of the total energy between lowHz and highHz, in dB.
double bandShareDb (const kicker::ui::Spectrum& spectrum, double lowHz, double highHz)
{
    double band = 0.0;
    double total = 0.0;
    for (size_t bin = 0; bin < spectrum.magnitudes.size(); ++bin)
    {
        const double power = static_cast<double> (spectrum.magnitudes[bin]) * spectrum.magnitudes[bin];
        const double hz = static_cast<double> (bin) * spectrum.binHz;
        total += power;
        if (hz >= lowHz && hz <= highHz)
            band += power;
    }
    return 10.0 * std::log10 (band / total);
}
}

TEST_CASE ("Settled fundamental matches Tune")
{
    kicker::KickParams params;
    CHECK_THAT (settledOf (params), WithinAbs (55.0, 2.0));

    params.tuneHz = 45.0f;
    CHECK_THAT (settledOf (params), WithinAbs (45.0, 2.0));

    params.tuneHz = 80.0f;
    params.drive = 1.0f;
    params.driveMode = kicker::DriveMode::hard;
    CHECK_THAT (settledOf (params), WithinAbs (80.0, 2.0));

    // A slow sweep, still settled before the 400 ms limit.
    params = {};
    params.sweepTimeMs = 90.0f;
    params.decayMs = 1200.0f;
    CHECK_THAT (settledOf (params), WithinAbs (55.0, 2.0));
}

TEST_CASE ("A kick that dies before its sweep settles reads between Tune and the sweep start")
{
    kicker::KickParams params;
    params.decayMs = 50.0f;
    params.sweepTimeMs = 100.0f;
    params.sweepSemitones = 12.0f;
    const double hz = settledOf (params);
    CHECK (hz > 55.0);
    CHECK (hz < 110.0);
}

TEST_CASE ("The whole kick's spectral peak sits above Tune because of the sweep")
{
    kicker::KickParams params;
    const double withSweep = kicker::ui::fundamentalHz (spectrumOf (params));
    params.sweepSemitones = 0.0f;
    const double withoutSweep = kicker::ui::fundamentalHz (spectrumOf (params));
    CHECK_THAT (withoutSweep, WithinAbs (55.0, 2.0));
    CHECK (withSweep > withoutSweep + 3.0);
}

TEST_CASE ("Settled fundamental falls back to the whole render when the tail is silent")
{
    kicker::KickParams params;
    params.sweepTimeMs = 25.0f;
    std::vector<float> shortHit (static_cast<size_t> (sampleRate * 0.6), 0.0f);
    for (size_t i = 0; i < 2400; ++i) // 50 ms of 60 Hz, then silence
        shortHit[i] = static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * 60.0 * static_cast<double> (i) / sampleRate));
    CHECK (kicker::ui::settledFundamentalHz (shortHit, sampleRate, params) > 0.0);
    CHECK (kicker::ui::settledFundamentalHz ({}, sampleRate, params) == 0.0);
}

TEST_CASE ("Fundamental interpolates between FFT bins")
{
    std::vector<float> sine (28800);
    for (size_t i = 0; i < sine.size(); ++i)
        sine[i] = static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * 1000.3 * static_cast<double> (i) / sampleRate));

    const auto spectrum = kicker::ui::computeSpectrum (sine, sampleRate);
    CHECK (spectrum.binHz > 1.0); // coarser than the accuracy asked for below
    CHECK_THAT (kicker::ui::fundamentalHz (spectrum, 2000.0), WithinAbs (1000.3, 0.5));
}

TEST_CASE ("More click puts more energy above 2 kHz")
{
    kicker::KickParams params;
    params.clickLevel = 0.0f;
    const double quiet = bandShareDb (spectrumOf (params), 2000.0, 20000.0);
    params.clickLevel = 1.0f;
    const double loud = bandShareDb (spectrumOf (params), 2000.0, 20000.0);
    CHECK (loud > quiet + 6.0);
}

TEST_CASE ("More drive puts more energy into the low harmonics")
{
    kicker::KickParams params;
    params.sweepSemitones = 0.0f;
    params.clickLevel = 0.0f;
    params.drive = 0.0f;
    const double clean = bandShareDb (spectrumOf (params), 100.0, 180.0); // 2x and 3x of 55 Hz
    params.drive = 1.0f;
    const double driven = bandShareDb (spectrumOf (params), 100.0, 180.0);
    CHECK (driven > clean + 6.0);
}

TEST_CASE ("Silent or empty signals have no fundamental")
{
    CHECK (kicker::ui::fundamentalHz (kicker::ui::computeSpectrum (std::vector<float> (4800, 0.0f), sampleRate)) == 0.0);
    CHECK (kicker::ui::fundamentalHz (kicker::ui::computeSpectrum ({}, sampleRate)) == 0.0);
    CHECK (kicker::ui::fundamentalHz ({}) == 0.0);
}

TEST_CASE ("Note names use A4 = 440 Hz and C4 = middle C")
{
    CHECK (kicker::ui::noteName (55.0) == "A1");
    CHECK (kicker::ui::noteName (110.0) == "A2");
    CHECK (kicker::ui::noteName (440.0) == "A4");
    CHECK (kicker::ui::noteName (261.63) == "C4");
    CHECK (kicker::ui::noteName (41.2) == "E1");
    CHECK (kicker::ui::noteName (56.6) == "A1"); // +49 cents still rounds to A1
    CHECK (kicker::ui::noteName (30.87) == "B0");
    CHECK (kicker::ui::noteName (0.0).isEmpty());
    CHECK (kicker::ui::noteName (-5.0).isEmpty());
}

TEST_CASE ("Spectrum display sits beside the waveform inside the fixed window")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    std::unique_ptr<KickerAudioProcessorEditor> editor (dynamic_cast<KickerAudioProcessorEditor*> (processor.createEditor()));

    CHECK (editor->getWidth() == 910);
    CHECK (editor->getHeight() == 646);

    const auto wave = editor->getWaveformDisplay().getBounds();
    const auto spectrum = editor->getSpectrumDisplay().getBounds();
    const juce::Rectangle<int> panel (16, 56, 878, 178);
    CHECK (editor->getDisplayBounds() == panel);
    CHECK (panel.contains (wave));
    CHECK (panel.contains (spectrum));
    CHECK (! wave.intersects (spectrum));
    CHECK (wave.getY() == spectrum.getY());
    CHECK (wave.getWidth() > spectrum.getWidth());
    CHECK (spectrum.getWidth() >= 180);
    CHECK (wave.getRight() < spectrum.getX()); // room for the divider
    CHECK (wave.getX() == panel.getX());
    CHECK (spectrum.getRight() == panel.getRight());
}

TEST_CASE ("Spectrum follows the waveform and only recomputes when the kick changes")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    std::unique_ptr<KickerAudioProcessorEditor> editor (dynamic_cast<KickerAudioProcessorEditor*> (processor.createEditor()));
    auto& spectrum = editor->getSpectrumDisplay();

    CHECK_THAT (spectrum.getFundamentalHz(), WithinAbs (55.0, 2.0));

    // Painting draws the prepared paths; it doesn't recompute anything.
    const int prepared = spectrum.getPrepareCount();
    spectrum.createComponentSnapshot (spectrum.getLocalBounds());
    spectrum.createComponentSnapshot (spectrum.getLocalBounds());
    CHECK (spectrum.getPrepareCount() == prepared);

    // A new Tune reaches the spectrum through the waveform's render.
    auto* tune = processor.state.getParameter (kicker::paramIds::tune);
    tune->setValueNotifyingHost (tune->convertTo0to1 (70.0f));
    editor->getWaveformDisplay().refreshNow();
    CHECK_THAT (spectrum.getFundamentalHz(), WithinAbs (70.0, 2.0));
    CHECK (spectrum.getPrepareCount() == prepared + 1);
}

TEST_CASE ("Spectrum covers the whole preview, so a late tail changes it")
{
    // Decay 1500 ms and Tail 1 %: the tail takes over at 1000 ms, past the 683 ms a 2^15 FFT covers.
    kicker::KickParams p;
    p.decayMs = 1500.0f;
    p.tailLevel = 0.01f;
    p.tailDecayMs = 1500.0f;
    CHECK (kicker::ui::WaveformDisplay::lengthSecondsFor (p) > 0.683);
    const auto shortTail = spectrumOver (p, 3.0); // same length for both, so the bins line up
    p.tailDecayMs = 3000.0f;
    CHECK (kicker::ui::WaveformDisplay::lengthSecondsFor (p) > 0.683);
    const auto longTail = spectrumOver (p, 3.0);

    REQUIRE (shortTail.magnitudes.size() > (1u << 15) / 2 + 1); // a bigger FFT than the 600 ms preview uses
    REQUIRE (longTail.magnitudes.size() == shortTail.magnitudes.size());

    // The two kicks only differ after 1000 ms, so the spectrum must change...
    float largestDb = 0.0f;
    for (size_t bin = 1; bin < shortTail.magnitudes.size(); ++bin)
        if (shortTail.magnitudes[bin] > 0.0f && longTail.magnitudes[bin] > 0.0f)
            largestDb = std::max (largestDb, std::abs (20.0f * std::log10 (longTail.magnitudes[bin] / shortTail.magnitudes[bin])));
    CHECK (largestDb > 0.1f); // a -40 dB tail is a small part of the energy, but it shows

    // ...whereas the first 683 ms, all a 2^15 FFT used to see, are identical.
    p.tailDecayMs = 1500.0f;
    const auto firstPartShort = spectrumOver (p, 0.68);
    p.tailDecayMs = 3000.0f;
    CHECK (spectrumOver (p, 0.68).magnitudes == firstPartShort.magnitudes);
}

TEST_CASE ("Spectrum of a tail-off preview is unchanged by the bigger FFT sizes")
{
    const kicker::KickParams p;
    CHECK (spectrumOf (p).magnitudes.size() == (1u << 15) / 2 + 1);
}
