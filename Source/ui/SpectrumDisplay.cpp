#include "ui/SpectrumDisplay.h"

#include <algorithm>
#include <cmath>

#include "ui/KickerLookAndFeel.h"

namespace kicker::ui
{
namespace
{
constexpr float labelRowHeight = 14.0f;
constexpr double gridHz[] = { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 };

juce::String hzLabel (double hz)
{
    return hz >= 1000.0 ? juce::String (juce::roundToInt (hz / 1000.0)) + "k" : juce::String (juce::roundToInt (hz));
}
}

SpectrumDisplay::SpectrumDisplay()
{
    setInterceptsMouseClicks (false, false);
}

void SpectrumDisplay::setSignal (const std::vector<float>& signal, double sampleRate, const KickParams& params)
{
    spectrum = computeSpectrum (signal, sampleRate);
    fundamental = settledFundamentalHz (signal, sampleRate, params);
    readout = fundamental > 0.0 ? juce::String (juce::roundToInt (fundamental)) + " Hz" + juce::String::fromUTF8 (" \xc2\xb7 ") + noteName (fundamental)
                                : juce::String();
    preparePaths();
    repaint();
}

void SpectrumDisplay::resized()
{
    preparePaths();
}

juce::Rectangle<float> SpectrumDisplay::plotArea() const
{
    return getLocalBounds().toFloat().reduced (12.0f, 0.0f).withTrimmedTop (28.0f).withTrimmedBottom (6.0f + labelRowHeight);
}

float SpectrumDisplay::xForHz (double hz) const
{
    const auto plot = plotArea();
    const double position = std::log (hz / minHz) / std::log (maxHz / minHz);
    return plot.getX() + plot.getWidth() * static_cast<float> (position);
}

void SpectrumDisplay::preparePaths()
{
    ++prepareCount;
    curve.clear();
    fill.clear();

    const auto plot = plotArea();
    const auto& magnitudes = spectrum.magnitudes;
    if (plot.isEmpty() || magnitudes.empty() || spectrum.binHz <= 0.0)
        return;

    const float peak = *std::max_element (magnitudes.begin(), magnitudes.end());
    if (peak <= 0.0f)
        return;

    const auto yForMagnitude = [&] (float magnitude)
    {
        const float ratioToPeak = magnitude / peak;
        const float db = ratioToPeak > 0.0f ? juce::jmax (floorDb, 20.0f * std::log10 (ratioToPeak)) : floorDb;
        return plot.getY() + plot.getHeight() * (db / floorDb);
    };

    // One point per pixel column: the loudest bin in the column, or an interpolated value where the
    // column is narrower than a bin (the low end of the log axis).
    const int columns = juce::roundToInt (plot.getWidth());
    const double ratio = std::log (maxHz / minHz);
    const double nyquist = spectrum.binHz * static_cast<double> (magnitudes.size() - 1);
    for (int column = 0; column <= columns; ++column)
    {
        const double lowHz = minHz * std::exp (ratio * (column - 0.5) / columns);
        const double highHz = minHz * std::exp (ratio * (column + 0.5) / columns);
        float magnitude = 0.0f;

        if (lowHz < nyquist)
        {
            const auto firstBin = static_cast<size_t> (std::ceil (lowHz / spectrum.binHz));
            const auto lastBin = std::min (magnitudes.size() - 1, static_cast<size_t> (std::floor (highHz / spectrum.binHz)));
            if (firstBin <= lastBin)
            {
                magnitude = *std::max_element (magnitudes.begin() + static_cast<std::ptrdiff_t> (firstBin),
                                               magnitudes.begin() + static_cast<std::ptrdiff_t> (lastBin) + 1);
            }
            else
            {
                const double position = std::sqrt (lowHz * highHz) / spectrum.binHz;
                const auto below = std::min (magnitudes.size() - 2, static_cast<size_t> (position));
                const auto fraction = static_cast<float> (position - static_cast<double> (below));
                magnitude = magnitudes[below] + (magnitudes[below + 1] - magnitudes[below]) * fraction;
            }
        }

        const float x = plot.getX() + static_cast<float> (column);
        const float y = yForMagnitude (magnitude);
        if (column == 0)
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
    }

    fill = curve;
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.lineTo (plot.getX(), plot.getBottom());
    fill.closeSubPath();

    if (fundamental > 0.0)
    {
        const auto bin = std::min (magnitudes.size() - 1, static_cast<size_t> (std::lround (fundamental / spectrum.binHz)));
        marker = { xForHz (fundamental), yForMagnitude (magnitudes[bin]) };
    }
}

void SpectrumDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto plot = plotArea();

    auto header = bounds.reduced (12.0f, 8.0f).withHeight (14.0f);
    g.setFont (font (sizes::valueFont));
    g.setColour (colours::muted);
    g.drawText ("Spectrum", header, juce::Justification::centredLeft);
    g.setColour (colours::accent);
    g.drawText (readout, header, juce::Justification::centredRight);

    // Grid and frequency labels, skipping labels that would collide with the previous one.
    const juce::Rectangle<float> labelRow (plot.getX(), plot.getBottom() + 4.0f, plot.getWidth(), labelRowHeight);
    g.setFont (font (sizes::valueFont - 1.5f));
    float lastLabelRight = labelRow.getX() - 1.0f;
    for (const double hz : gridHz)
    {
        const float x = xForHz (hz);
        g.setColour (colours::divider);
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());

        const auto label = hzLabel (hz);
        const float labelWidth = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label) + 2.0f;
        const float left = x - labelWidth * 0.5f;
        if (left > lastLabelRight + 4.0f && left + labelWidth <= labelRow.getRight())
        {
            g.setColour (colours::muted.withAlpha (0.7f));
            g.drawText (label, juce::Rectangle<float> (left, labelRow.getY(), labelWidth, labelRow.getHeight()),
                        juce::Justification::centred);
            lastLabelRight = left + labelWidth;
        }
    }

    g.setColour (colours::divider);
    g.drawHorizontalLine (juce::roundToInt (plot.getBottom()), plot.getX(), plot.getRight());

    g.setColour (colours::accent.withAlpha (0.18f));
    g.fillPath (fill);
    g.setColour (colours::accent);
    g.strokePath (curve, juce::PathStrokeType (1.25f));

    if (fundamental > 0.0)
    {
        g.setColour (colours::text);
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (marker));
    }
}
}
