#include "ui/SpectrumDisplay.h"

#include <algorithm>
#include <cmath>

#include "ui/KickerTheme.h"

namespace kicker::ui
{
namespace
{
constexpr float labelRowHeight = 14.0f;
constexpr double gridHz[] = { 50.0, 200.0, 1000.0, 5000.0 };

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
    return getLocalBounds().toFloat().reduced (14.0f, 0.0f).withTrimmedTop (36.0f).withTrimmedBottom (6.0f + labelRowHeight);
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
    const auto colour = moduleColours::output;

    const auto header = bounds.reduced (14.0f, 0.0f).withY (12.0f).withHeight (14.0f);
    g.setFont (suite::fonts::ui (12.0f));
    g.setColour (suite::colours::muted);
    g.drawText ("Output spectrum", header, juce::Justification::centredLeft);
    g.setFont (suite::fonts::mono (11.0f, true));
    g.setColour (colour);
    g.drawText (readout, header, juce::Justification::centredRight);

    // Frequency labels, skipping any that would collide with the previous one.
    const juce::Rectangle<float> labelRow (plot.getX(), plot.getBottom() + 4.0f, plot.getWidth(), labelRowHeight);
    g.setFont (suite::fonts::mono (9.0f));
    g.setColour (suite::colours::muted);
    float lastLabelRight = labelRow.getX() - 1.0f;
    for (const double hz : gridHz)
    {
        const auto label = hzLabel (hz);
        const float labelWidth = suite::textWidth (g.getCurrentFont(), label) + 2.0f;
        const float left = xForHz (hz) - labelWidth * 0.5f;
        if (left > lastLabelRight + 4.0f && left + labelWidth <= labelRow.getRight())
        {
            g.drawText (label, juce::Rectangle<float> (left, labelRow.getY(), labelWidth, labelRow.getHeight()),
                        juce::Justification::centred);
            lastLabelRight = left + labelWidth;
        }
    }

    g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.45f), plot.getX(), plot.getY(),
                                             colour.withAlpha (0.0f), plot.getX(), plot.getBottom(), false));
    g.fillPath (fill);
    g.setColour (colour);
    g.strokePath (curve, juce::PathStrokeType (1.25f));

    if (fundamental > 0.0)
    {
        g.setColour (suite::colours::text);
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (marker));
    }
}
}
