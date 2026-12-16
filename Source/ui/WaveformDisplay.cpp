#include "ui/WaveformDisplay.h"

#include <cmath>

#include "dsp/KickVoice.h"
#include "ui/KickerTheme.h"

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
    if (! tailIsOn (params))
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

juce::String WaveformDisplay::lengthText() const
{
    return lengthSeconds < 1.0 ? juce::String (juce::roundToInt (lengthSeconds * 1000.0)) + " ms"
                               : juce::String (lengthSeconds, 1) + " s";
}

namespace
{
// A label on the plot, on a dark backing so it stays readable over the waveform.
void drawPlotLabel (juce::Graphics& g, const juce::String& text, juce::Colour colour, juce::Point<float> topLeft)
{
    const auto font = suite::fonts::mono (10.0f);
    const auto box = juce::Rectangle<float> (topLeft.x, topLeft.y, suite::textWidth (font, text) + 8.0f, 14.0f);
    g.setColour (suite::colours::card.withAlpha (0.85f));
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (colour);
    g.setFont (font);
    g.drawText (text, box, juce::Justification::centred);
}

// One decimal below 10, whole numbers above, and no trailing ".0": "8", "2.5", "36", "120".
juce::String shortNumber (float value)
{
    if (value >= 9.95f)
        return juce::String (juce::roundToInt (value));
    const auto text = juce::String (value, 1);
    return text.endsWith (".0") ? text.dropLastCharacters (2) : text;
}
}

juce::String WaveformDisplay::pitchText() const
{
    if (shownParams.sweepSemitones < 0.05f)
        return "pitch flat";

    // Time is the exponential decay's time constant: the offset is down to 37 % (not zero) after one τ.
    return "pitch +" + shortNumber (shownParams.sweepSemitones) + juce::String::fromUTF8 (" st \xc2\xb7 \xcf\x84 ")
         + shortNumber (shownParams.sweepTimeMs) + " ms";
}

juce::String WaveformDisplay::clickText() const
{
    return "click " + shortNumber (shownParams.clickLengthMs) + " ms";
}

juce::Rectangle<float> WaveformDisplay::plotArea() const
{
    return getLocalBounds().toFloat().withTrimmedLeft (16.0f).withTrimmedRight (14.0f).withTrimmedTop (38.0f).withTrimmedBottom (16.0f);
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    // The editor draws the card behind this display and the spectrum display.
    const auto bounds = getLocalBounds().toFloat();
    const auto header = bounds.withTrimmedLeft (16.0f).withTrimmedRight (14.0f).withY (12.0f).withHeight (14.0f);
    suite::drawLegend (g, header, { { moduleColours::body, "Body" }, { moduleColours::pitch, "Pitch" },
                                    { moduleColours::click, "Click" }, { moduleColours::ampEnv, "Env" } });
    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::mono (11.0f));
    g.drawText ("first " + lengthText(), header, juce::Justification::centredRight);

    const auto plot = plotArea();
    const float centreY = plot.getCentreY();
    const float halfHeight = plot.getHeight() * 0.5f;
    const float lengthMs = static_cast<float> (lengthSeconds * 1000.0);
    const auto xForMs = [&] (float ms) { return plot.getX() + plot.getWidth() * ms / lengthMs; };

    // Amp envelope as a filled area round the centre line; the tail part in the envelope colour.
    juce::Path tailOutline;
    {
        const float takeoverMs = tailTakeoverMs (shownParams);
        const int columns = juce::roundToInt (plot.getWidth());
        juce::Path bodyArea, tailArea;
        std::vector<juce::Point<float>> upper;
        upper.reserve (static_cast<size_t> (columns + 1));
        for (int column = 0; column <= columns; ++column)
        {
            const float ms = lengthMs * static_cast<float> (column) / static_cast<float> (columns);
            const float gain = std::pow (10.0f, ampEnvelopeDb (shownParams, ms) / 20.0f);
            upper.push_back ({ plot.getX() + static_cast<float> (column), centreY - gain * halfHeight });
        }

        const auto addArea = [&] (juce::Path& area, size_t first, size_t last)
        {
            if (last <= first)
                return;
            area.startNewSubPath (upper[first]);
            for (size_t i = first + 1; i <= last; ++i)
                area.lineTo (upper[i]);
            for (size_t i = last + 1; i-- > first;)
                area.lineTo (upper[i].x, 2.0f * centreY - upper[i].y);
            area.closeSubPath();
        };

        const auto last = upper.size() - 1;
        size_t split = last;
        if (takeoverMs >= 0.0f && takeoverMs < lengthMs)
            split = static_cast<size_t> (juce::jlimit (0, columns, juce::roundToInt (xForMs (takeoverMs) - plot.getX())));
        addArea (bodyArea, 0, split);
        addArea (tailArea, split, last);

        g.setColour (moduleColours::body.withAlpha (0.08f));
        g.fillPath (bodyArea);
        g.setColour (moduleColours::ampEnv.withAlpha (0.16f));
        g.fillPath (tailArea);

        // The tail's outline goes on top of the waveform (drawn below), so it shows even under a loud kick.
        if (split < last)
        {
            tailOutline.startNewSubPath (upper[split]);
            for (size_t i = split + 1; i <= last; ++i)
                tailOutline.lineTo (upper[i]);
            tailOutline.startNewSubPath (upper[split].x, 2.0f * centreY - upper[split].y);
            for (size_t i = split + 1; i <= last; ++i)
                tailOutline.lineTo (upper[i].x, 2.0f * centreY - upper[i].y);
        }
    }

    g.setColour (suite::colours::border);
    g.drawHorizontalLine (juce::roundToInt (centreY), plot.getX(), plot.getRight());

    // Click window
    if (shownParams.clickLevel > 0.0f)
    {
        const float right = xForMs (shownParams.clickLengthMs);
        g.setColour (moduleColours::click.withAlpha (0.5f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (plot.getX(), plot.getY(), juce::jmax (plot.getX() + 1.0f, right), plot.getBottom()));
    }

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

        g.setColour (moduleColours::body);
        g.strokePath (wave, juce::PathStrokeType (1.0f));
    }

    // Pitch sweep: octaves above Tune, from the top of the plot (4 octaves) down to the bottom (at Tune).
    {
        juce::Path pitch;
        const int steps = 200;
        const float tau = std::max (shownParams.sweepTimeMs, 0.1f);
        for (int step = 0; step <= steps; ++step)
        {
            const float tMs = lengthMs * static_cast<float> (step) / steps;
            const float octaves = shownParams.sweepSemitones / 12.0f * std::exp (-tMs / tau);
            const float x = plot.getX() + plot.getWidth() * static_cast<float> (step) / steps;
            const float y = plot.getBottom() - plot.getHeight() * (octaves / maxSweepOctaves);
            if (step == 0)
                pitch.startNewSubPath (x, y);
            else
                pitch.lineTo (x, y);
        }

        g.setColour (moduleColours::pitch);
        g.strokePath (pitch, juce::PathStrokeType (1.5f));
    }

    g.setColour (moduleColours::ampEnv);
    g.strokePath (tailOutline, juce::PathStrokeType (1.25f));

    // Labels go on top of everything.
    drawPlotLabel (g, pitchText(), moduleColours::pitch, { plot.getX() + 50.0f, plot.getY() + 2.0f });
    if (shownParams.clickLevel > 0.0f)
        drawPlotLabel (g, clickText(), moduleColours::click,
                       { juce::jmax (plot.getX(), xForMs (shownParams.clickLengthMs)) + 4.0f, plot.getBottom() - 16.0f });

    if (playheadStart >= 0.0)
    {
        const double elapsed = juce::Time::getMillisecondCounterHiRes() - playheadStart;
        const float progress = static_cast<float> (elapsed / (lengthSeconds * 1000.0));
        const float x = plot.getX() + plot.getWidth() * juce::jlimit (0.0f, 1.0f, progress);
        g.setColour (suite::colours::text.withAlpha (0.6f * (1.0f - progress)));
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
    }
}
}
