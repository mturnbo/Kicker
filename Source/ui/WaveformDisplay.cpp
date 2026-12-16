#include "ui/WaveformDisplay.h"

#include <cmath>

#include "dsp/KickVoice.h"
#include "ui/KickerLookAndFeel.h"

namespace kicker::ui
{
namespace
{
constexpr double minRenderIntervalMs = 50.0; // at most ~20 redraws a second
constexpr float maxSweepOctaves = 4.0f; // the Sweep parameter's 48 st maximum

bool sameParams (const KickParams& a, const KickParams& b)
{
    using juce::exactlyEqual;
    return exactlyEqual (a.tuneHz, b.tuneHz) && exactlyEqual (a.shape, b.shape) && exactlyEqual (a.holdMs, b.holdMs)
        && exactlyEqual (a.decayMs, b.decayMs) && exactlyEqual (a.tailLevel, b.tailLevel)
        && exactlyEqual (a.tailDecayMs, b.tailDecayMs)
        && exactlyEqual (a.sweepSemitones, b.sweepSemitones) && exactlyEqual (a.sweepTimeMs, b.sweepTimeMs)
        && exactlyEqual (a.clickLevel, b.clickLevel) && exactlyEqual (a.clickToneHz, b.clickToneHz)
        && exactlyEqual (a.clickLengthMs, b.clickLengthMs) && exactlyEqual (a.drive, b.drive)
        && a.driveMode == b.driveMode && exactlyEqual (a.toneHz, b.toneHz) && exactlyEqual (a.levelDb, b.levelDb)
        && exactlyEqual (a.velocitySensitivity, b.velocitySensitivity);
}
}

double WaveformDisplay::lengthSecondsFor (const KickParams& params)
{
    if (params.tailLevel <= 0.0f)
        return defaultLengthSeconds;

    // Round up to the next 100 ms so the length doesn't jitter while a knob moves.
    const double seconds = std::ceil (envelopeLengthMs (params) / 100.0) / 10.0;
    return juce::jlimit (defaultLengthSeconds, maxLengthSeconds, seconds);
}

WaveformDisplay::WaveformDisplay (std::function<KickParams()> paramsSource)
    : readParams (std::move (paramsSource))
{
    setInterceptsMouseClicks (false, false);
    refreshNow();
    startTimerHz (30);
}

void WaveformDisplay::refreshNow()
{
    shownParams = readParams();
    lastRenderMs = juce::Time::getMillisecondCounterHiRes();
    ++renderCount;
    lengthSeconds = lengthSecondsFor (shownParams);
    waveform = renderKick (shownParams, renderSampleRate, static_cast<int> (renderSampleRate * lengthSeconds));
    if (onRendered)
        onRendered (waveform, renderSampleRate, shownParams);
    repaint();
}

void WaveformDisplay::flashPlayhead()
{
    playheadStart = juce::Time::getMillisecondCounterHiRes();
}

void WaveformDisplay::timerCallback()
{
    update (juce::Time::getMillisecondCounterHiRes());
}

void WaveformDisplay::update (double now)
{
    // Throttle rather than debounce, so the preview keeps moving during a knob drag or automation ramp.
    if (now - lastRenderMs >= minRenderIntervalMs && ! sameParams (readParams(), shownParams))
    {
        refreshNow();
        lastRenderMs = now;
    }

    if (playheadStart >= 0.0)
    {
        if (now - playheadStart > lengthSeconds * 1000.0)
            playheadStart = -1.0;
        repaint();
    }
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    // The editor draws the panel behind this display and the spectrum display.
    const auto bounds = getLocalBounds().toFloat();

    auto header = bounds.reduced (12.0f, 8.0f).withHeight (14.0f);
    g.setColour (colours::muted);
    g.setFont (font (sizes::valueFont));
    const juce::String length = lengthSeconds < 1.0 ? juce::String (juce::roundToInt (lengthSeconds * 1000.0)) + " ms"
                                                    : juce::String (lengthSeconds, 1) + " s";
    g.drawText ("Waveform, first " + length, header, juce::Justification::centredLeft);

    // Legend: dashed accent line + label
    const juce::String legend ("pitch sweep");
    const float legendTextWidth = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), legend) + 2.0f;
    const auto legendText = header.removeFromRight (legendTextWidth);
    g.drawText (legend, legendText, juce::Justification::centredRight);
    const float ly = legendText.getCentreY();
    const float lx = legendText.getX() - 28.0f;
    const float dashes[] = { 4.0f, 3.0f };
    g.setColour (colours::accent);
    g.drawDashedLine ({ lx, ly, lx + 20.0f, ly }, dashes, 2, 1.5f);

    const auto plot = bounds.reduced (12.0f, 0.0f).withTrimmedTop (28.0f).withTrimmedBottom (10.0f);
    const float centreY = plot.getCentreY();
    const float halfHeight = plot.getHeight() * 0.5f;

    g.setColour (colours::divider);
    g.drawHorizontalLine (juce::roundToInt (centreY), plot.getX(), plot.getRight());

    // Waveform: min/max per pixel column.
    if (! waveform.empty())
    {
        const int columns = juce::roundToInt (plot.getWidth());
        const double samplesPerColumn = static_cast<double> (waveform.size()) / columns;
        juce::Path wave;

        for (int column = 0; column < columns; ++column)
        {
            const auto begin = static_cast<size_t> (column * samplesPerColumn);
            const auto end = std::min (waveform.size(), static_cast<size_t> ((column + 1) * samplesPerColumn) + 1);
            float low = 0.0f;
            float high = 0.0f;
            for (size_t i = begin; i < end; ++i)
            {
                low = std::min (low, waveform[i]);
                high = std::max (high, waveform[i]);
            }

            const float x = plot.getX() + static_cast<float> (column);
            const float yHigh = centreY - juce::jlimit (-1.0f, 1.0f, high) * halfHeight;
            const float yLow = centreY - juce::jlimit (-1.0f, 1.0f, low) * halfHeight;
            if (column == 0)
                wave.startNewSubPath (x, yHigh);
            wave.lineTo (x, yHigh);
            wave.lineTo (x, yLow);
        }

        g.setColour (colours::text.withAlpha (0.85f));
        g.strokePath (wave, juce::PathStrokeType (1.0f));
    }

    // Pitch sweep: octaves above Tune, from the top of the plot (4 octaves) down to the bottom (at Tune).
    {
        juce::Path pitch;
        const int steps = 200;
        const float tau = std::max (shownParams.sweepTimeMs, 0.1f);
        for (int step = 0; step <= steps; ++step)
        {
            const float tMs = static_cast<float> (lengthSeconds * 1000.0) * static_cast<float> (step) / steps;
            const float octaves = shownParams.sweepSemitones / 12.0f * std::exp (-tMs / tau);
            const float x = plot.getX() + plot.getWidth() * static_cast<float> (step) / steps;
            const float y = plot.getBottom() - plot.getHeight() * (octaves / maxSweepOctaves);
            if (step == 0)
                pitch.startNewSubPath (x, y);
            else
                pitch.lineTo (x, y);
        }

        juce::Path dashed;
        juce::PathStrokeType stroke (1.5f);
        stroke.createDashedStroke (dashed, pitch, dashes, 2);
        g.setColour (colours::accent);
        g.fillPath (dashed);
    }

    if (playheadStart >= 0.0)
    {
        const double elapsed = juce::Time::getMillisecondCounterHiRes() - playheadStart;
        const float progress = static_cast<float> (elapsed / (lengthSeconds * 1000.0));
        const float x = plot.getX() + plot.getWidth() * juce::jlimit (0.0f, 1.0f, progress);
        g.setColour (colours::accent.withAlpha (0.6f * (1.0f - progress)));
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
    }
}
}
