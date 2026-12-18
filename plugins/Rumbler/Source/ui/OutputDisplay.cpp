#include "ui/OutputDisplay.h"

#include "PluginProcessor.h"

#include <cmath>

namespace rumbler::ui
{
namespace
{
constexpr int padding = 14;
constexpr float silenceThreshold = 1.0e-4f;
constexpr float floorDb = -60.0f;
constexpr double lowestHz = 30.0;
constexpr double highestHz = 16000.0;
constexpr int scopeWindow = 1024; // samples shown, from a rising zero crossing of the mix

const std::array<juce::Colour, 4>& traceColours()
{
    static const std::array<juce::Colour, 4> colours { suite::colours::text, suite::palette::yellow, suite::palette::blue,
                                                       suite::palette::violet };
    return colours;
}
}

OutputDisplay::OutputDisplay (RumblerAudioProcessor& p) : processor (p)
{
    for (auto& channel : audio)
        channel.assign (scopeSamples, 0.0f);
    fftData.assign (static_cast<size_t> (2 << fftOrder), 0.0f);
    for (int bar = 0; bar < numBars; ++bar)
        barColourBand[static_cast<size_t> (bar)] = static_cast<float> (lowestHz * std::pow (highestHz / lowestHz, static_cast<double> (bar + 1) / numBars));
    setInterceptsMouseClicks (false, false);
    setTitle ("Output scope and spectrum");
    startTimerHz (30);
}

juce::Rectangle<float> OutputDisplay::scopeArea() const
{
    return getLocalBounds().toFloat().withTrimmedRight (static_cast<float> (spectrumWidth + 1)).reduced (padding, 0).withTrimmedTop (16.0f).withTrimmedBottom (6.0f);
}

juce::Rectangle<float> OutputDisplay::spectrumArea() const
{
    return getLocalBounds().toFloat().removeFromRight (static_cast<float> (spectrumWidth)).reduced (padding, 10.0f).withTrimmedTop (20.0f);
}

void OutputDisplay::resized()
{
    prepareScope();
}

void OutputDisplay::refresh()
{
    for (int channel = 0; channel < 4; ++channel)
        processor.copyScope (channel, audio[static_cast<size_t> (channel)].data(), scopeSamples);

    float peak = 0.0f;
    for (const float sample : audio[0])
        peak = std::max (peak, std::abs (sample));
    const bool wasSilent = silent;
    silent = peak < silenceThreshold;
    if (silent && wasSilent)
        return; // nothing new to draw

    prepareScope();
    prepareSpectrum();
    repaint();
}

void OutputDisplay::prepareScope()
{
    const auto area = scopeArea();
    for (auto& path : paths)
        path.clear();
    if (silent || area.isEmpty())
        return;

    // Start at the latest rising zero crossing that leaves a full window, so a held note stands still.
    const auto& mix = audio[0];
    int start = scopeSamples - scopeWindow;
    for (int i = scopeSamples - scopeWindow; i > 1; --i)
    {
        if (mix[static_cast<size_t> (i - 1)] < 0.0f && mix[static_cast<size_t> (i)] >= 0.0f)
        {
            start = i;
            break;
        }
    }

    const float midY = area.getCentreY();
    const float halfHeight = area.getHeight() * 0.5f;
    const int columns = juce::jmax (2, juce::roundToInt (area.getWidth()));
    for (size_t channel = 0; channel < 4; ++channel)
    {
        auto& path = paths[channel];
        for (int x = 0; x < columns; ++x)
        {
            const int index = start + x * (scopeWindow - 1) / (columns - 1);
            const float value = juce::jlimit (-1.0f, 1.0f, audio[channel][static_cast<size_t> (index)]);
            const float px = area.getX() + static_cast<float> (x);
            const float py = midY - value * halfHeight;
            if (x == 0)
                path.startNewSubPath (px, py);
            else
                path.lineTo (px, py);
        }
    }
}

void OutputDisplay::prepareSpectrum()
{
    if (silent)
    {
        bars.fill (0.0f);
        return;
    }

    const int size = 1 << fftOrder;
    std::fill (fftData.begin(), fftData.end(), 0.0f);
    std::copy (audio[0].end() - size, audio[0].end(), fftData.begin());
    window.multiplyWithWindowingTable (fftData.data(), static_cast<size_t> (size));
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    const double sampleRate = processor.getScopeSampleRate();
    const double binHz = sampleRate / size;
    const float normalise = 4.0f / static_cast<float> (size);
    for (int bar = 0; bar < numBars; ++bar)
    {
        const double fromHz = lowestHz * std::pow (highestHz / lowestHz, static_cast<double> (bar) / numBars);
        const double toHz = lowestHz * std::pow (highestHz / lowestHz, static_cast<double> (bar + 1) / numBars);
        const int fromBin = juce::jlimit (1, size / 2 - 1, static_cast<int> (fromHz / binHz));
        const int toBin = juce::jlimit (fromBin, size / 2 - 1, static_cast<int> (toHz / binHz));
        float magnitude = 0.0f;
        for (int bin = fromBin; bin <= toBin; ++bin)
            magnitude = std::max (magnitude, fftData[static_cast<size_t> (bin)] * normalise);
        const float db = juce::Decibels::gainToDecibels (magnitude, floorDb);
        const float target = juce::jlimit (0.0f, 1.0f, (db - floorDb) / -floorDb);
        // Rise at once, fall gently.
        bars[static_cast<size_t> (bar)] = std::max (target, bars[static_cast<size_t> (bar)] * 0.85f);
    }
}

void OutputDisplay::paint (juce::Graphics& g)
{
    suite::drawCard (g, getLocalBounds().toFloat());

    const auto bounds = getLocalBounds();
    suite::drawLegend (g, bounds.toFloat().withTrimmedLeft (padding).withTrimmedTop (8.0f).withHeight (12.0f),
                       { { suite::palette::yellow, "Squelch" }, { suite::palette::blue, "Body" }, { suite::palette::violet, "Sub" } });

    // Layers first and faint, the mix on top.
    const std::array<float, 4> alphas { 1.0f, 0.7f, 0.55f, 0.55f };
    const std::array<float, 4> widths { 1.6f, 1.2f, 1.2f, 1.5f };
    for (size_t channel : { size_t { 3 }, size_t { 2 }, size_t { 1 }, size_t { 0 } })
    {
        g.setColour (traceColours()[channel].withAlpha (alphas[channel]));
        g.strokePath (paths[channel], juce::PathStrokeType (widths[channel]));
    }
    if (silent)
    {
        g.setColour (suite::colours::border);
        const auto area = scopeArea();
        g.drawHorizontalLine (juce::roundToInt (area.getCentreY()), area.getX(), area.getRight());
    }

    const float dividerX = static_cast<float> (bounds.getRight() - spectrumWidth - 1);
    g.setColour (suite::colours::border);
    g.fillRect (juce::Rectangle<float> (dividerX, 14.0f, 1.0f, static_cast<float> (bounds.getHeight()) - 28.0f));

    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::ui (11.0f));
    g.drawText ("Spectrum", juce::Rectangle<float> (dividerX + 1.0f + padding, 8.0f, 100.0f, 14.0f), juce::Justification::centredLeft);

    const auto area = spectrumArea();
    const float gap = 2.0f;
    const float barWidth = (area.getWidth() - gap * (numBars - 1)) / numBars;
    for (size_t bar = 0; bar < static_cast<size_t> (numBars); ++bar)
    {
        const float height = std::max (1.0f, bars[bar] * area.getHeight());
        const float x = area.getX() + static_cast<float> (bar) * (barWidth + gap);
        const float top = barColourBand[bar];
        g.setColour (top < 120.0f ? suite::palette::violet : top < 1000.0f ? suite::palette::blue : suite::palette::yellow);
        if (bars[bar] <= 0.0f)
            g.setColour (suite::colours::knobTrack);
        g.fillRoundedRectangle (x, area.getBottom() - height, barWidth, height, 1.0f);
    }
}
}
