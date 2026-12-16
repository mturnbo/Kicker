#include "ui/SampleDisplay.h"
#include "ui/ChopperTheme.h"

#include <array>
#include <cmath>

namespace chopper::ui
{
namespace
{
constexpr int padding = 16;
constexpr int topRowHeight = 30;
constexpr int waveformTop = 42;
constexpr int waveformHeight = 124;
constexpr int timelineHeight = 28;
constexpr int loadButtonWidth = 96;
constexpr int loadButtonHeight = 22;
constexpr int transportButtonSize = 22;
constexpr int buttonGap = 6;
constexpr int midiLightWidth = 56;
constexpr float minLabelSpacing = 36.0f;
constexpr float minTickSpacing = 5.0f;

const juce::Colour waveformColour = suite::colours::text.withAlpha (0.72f);
const juce::Colour errorColour = suite::palette::rose;
const juce::Colour hoverColour = suite::palette::violet;
const juce::Colour playheadColour = suite::palette::teal;

constexpr std::array<TimelineSpacing, 6> spacings { {
    { 0.01, 0.05, 2 },
    { 0.02, 0.1, 1 },
    { 0.05, 0.25, 2 },
    { 0.1, 0.5, 1 },
    { 0.2, 1.0, 1 },
    { 0.5, 2.5, 1 },
} };
constexpr size_t defaultSpacing = 3;
}

TransportButton::TransportButton (Kind k)
    : juce::Button (k == Kind::rewind ? "Rewind to start" : "Play"), kind (k)
{
    setTooltip (kind == Kind::rewind ? "Rewind to the start" : "Play the sample from where it was paused");
}

void TransportButton::setShowsPause (bool shouldShowPause)
{
    if (kind != Kind::playPause || shouldShowPause == pauseShown)
        return;
    pauseShown = shouldShowPause;
    setName (pauseShown ? "Pause" : "Play");
    setTitle (getName());
    setTooltip (pauseShown ? "Pause (Play continues from here)" : "Play the sample from where it was paused");
    repaint();
}

void TransportButton::paintButton (juce::Graphics& g, bool isMouseOverButton, bool isButtonDown)
{
    getLookAndFeel().drawButtonBackground (g, *this, {}, isMouseOverButton, isButtonDown);

    const auto icon = getLocalBounds().toFloat().withSizeKeepingCentre (10.0f, 10.0f);
    g.setColour (isEnabled() ? suite::colours::text : suite::colours::muted.withAlpha (0.5f));

    juce::Path path;
    if (kind == Kind::rewind)
    {
        // |<  a bar and a triangle pointing left
        path.addRectangle (icon.getX(), icon.getY(), 2.0f, icon.getHeight());
        path.addTriangle (icon.getRight(), icon.getY(), icon.getRight(), icon.getBottom(), icon.getX() + 2.5f, icon.getCentreY());
    }
    else if (pauseShown)
    {
        path.addRectangle (icon.getX() + 1.0f, icon.getY(), 3.0f, icon.getHeight());
        path.addRectangle (icon.getRight() - 4.0f, icon.getY(), 3.0f, icon.getHeight());
    }
    else
    {
        path.addTriangle (icon.getX() + 1.0f, icon.getY(), icon.getX() + 1.0f, icon.getBottom(), icon.getRight(), icon.getCentreY());
    }
    g.fillPath (path);
}

const juce::String SampleDisplay::emptyPrompt = "Drop a WAV, AIFF, MP3, FLAC or ALAC up to 10 s";

TimelineSpacing chooseTimelineSpacing (double lengthSeconds, float widthPixels)
{
    size_t index = defaultSpacing;
    // A short sample gets finer steps, so there are at least two labelled steps along it.
    while (index > 0 && lengthSeconds < 2.0 * spacings[index].label)
        --index;

    // Coarser steps when the labels or ticks would crowd each other.
    const double pixelsPerSecond = lengthSeconds > 0.0 ? widthPixels / lengthSeconds : 0.0;
    while (index + 1 < spacings.size()
           && (spacings[index].label * pixelsPerSecond < minLabelSpacing || spacings[index].tick * pixelsPerSecond < minTickSpacing))
        ++index;

    return spacings[index];
}

SampleDisplay::SampleDisplay()
{
    loadButton.setTooltip ("Choose a WAV, AIFF, MP3, FLAC or Apple Lossless file up to 10 s, or drop one onto the window");
    addAndMakeVisible (loadButton);
    addAndMakeVisible (rewindButton);
    addAndMakeVisible (playButton);
    rewindButton.setEnabled (false);
    playButton.setEnabled (false);
}

void SampleDisplay::setPlaying (bool isPlaying)
{
    playButton.setShowsPause (isPlaying);
}

void SampleDisplay::setMidiLit (bool lit)
{
    if (lit == midiLit)
        return;
    midiLit = lit;
    repaint (getMidiLightArea());
}

juce::Rectangle<int> SampleDisplay::getMidiLightArea() const
{
    return { rewindButton.getX() - buttonGap - midiLightWidth, rewindButton.getY(), midiLightWidth, transportButtonSize };
}

void SampleDisplay::setSample (std::shared_ptr<const Sample> newSample)
{
    if (newSample == sample)
        return;
    sample = std::move (newSample);
    rewindButton.setEnabled (sample != nullptr);
    playButton.setEnabled (sample != nullptr);
    rebuildPeaks();
    repaint();
}

void SampleDisplay::setError (const juce::String& message)
{
    if (message == error)
        return;
    error = message;
    repaint();
}

void SampleDisplay::setLoading (bool isLoading)
{
    if (isLoading == loading)
        return;
    loading = isLoading;
    repaint();
}

void SampleDisplay::setDragHover (bool hovering)
{
    if (hovering == dragHover)
        return;
    dragHover = hovering;
    repaint();
}

void SampleDisplay::setSlices (const Slices& newSlices, int newSelectedPad)
{
    bool changed = newSelectedPad != selectedPad;
    for (size_t pad = 0; pad < slices.size(); ++pad)
        changed = changed || ! juce::exactlyEqual (slices[pad].start, newSlices[pad].start)
               || ! juce::exactlyEqual (slices[pad].end, newSlices[pad].end);
    if (! changed)
        return;
    slices = newSlices;
    selectedPad = newSelectedPad;
    repaint (getWaveformArea());
}

void SampleDisplay::setPlayhead (double seconds)
{
    if (juce::exactlyEqual (seconds, playhead))
        return;
    playhead = seconds;
    repaint (getWaveformArea().expanded (2, 0));
}

juce::Rectangle<int> SampleDisplay::getWaveformArea() const
{
    return { padding, waveformTop, getWidth() - 2 * padding, waveformHeight };
}

juce::Rectangle<int> SampleDisplay::getTimelineArea() const
{
    return getWaveformArea().withY (waveformTop + waveformHeight).withHeight (timelineHeight);
}

juce::String SampleDisplay::getTitleText() const
{
    return sample != nullptr ? sample->fileName : juce::String ("No sample");
}

juce::String SampleDisplay::getDetailText() const
{
    if (loading)
        return juce::String::fromUTF8 ("Loading\xe2\x80\xa6");
    if (sample == nullptr)
        return {};

    const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
    const auto channels = sample->original.getNumChannels() == 1 ? "Mono" : "Stereo";
    return juce::String (sample->lengthSeconds(), 2) + " s" + dot
         + juce::String (sample->originalSampleRate / 1000.0, 1) + " kHz" + dot + channels;
}

void SampleDisplay::resized()
{
    const int buttonY = (topRowHeight - loadButtonHeight) / 2 + 6;
    loadButton.setBounds (getWidth() - padding - loadButtonWidth, buttonY, loadButtonWidth, loadButtonHeight);
    playButton.setBounds (loadButton.getX() - buttonGap - transportButtonSize, buttonY, transportButtonSize, transportButtonSize);
    rewindButton.setBounds (playButton.getX() - buttonGap - transportButtonSize, buttonY, transportButtonSize, transportButtonSize);
    rebuildPeaks();
}

void SampleDisplay::rebuildPeaks()
{
    peaks.clear();
    const int columns = getWaveformArea().getWidth();
    if (sample == nullptr || columns <= 0)
        return;

    const auto& audio = sample->original;
    const int numSamples = audio.getNumSamples();
    peaks.reserve (static_cast<size_t> (columns));
    for (int column = 0; column < columns; ++column)
    {
        const int start = static_cast<int> (static_cast<juce::int64> (column) * numSamples / columns);
        const int end = juce::jmax (start + 1, static_cast<int> (static_cast<juce::int64> (column + 1) * numSamples / columns));
        float low = 0.0f, high = 0.0f;
        for (int channel = 0; channel < audio.getNumChannels(); ++channel)
        {
            const auto range = juce::FloatVectorOperations::findMinAndMax (audio.getReadPointer (channel, start),
                                                                           juce::jmin (end, numSamples) - start);
            low = juce::jmin (low, range.getStart());
            high = juce::jmax (high, range.getEnd());
        }
        peaks.emplace_back (low, high);
    }
}

void SampleDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    suite::drawCard (g, bounds);
    if (dragHover)
    {
        g.setColour (hoverColour);
        g.drawRoundedRectangle (bounds.reduced (1.0f), suite::sizes::cardRadius, 2.0f);
    }

    // Top row: file name, details, and any error from the last load.
    // MIDI-in light, left of the transport: lit briefly for each note from the host.
    {
        const auto area = getMidiLightArea().toFloat();
        const auto dot = area.withWidth (8.0f).withSizeKeepingCentre (8.0f, 8.0f);
        g.setColour (midiLit ? suite::palette::teal : suite::palette::teal.withAlpha (0.25f));
        g.fillEllipse (dot);
        g.setColour (midiLit ? suite::colours::text : suite::colours::muted);
        g.setFont (suite::fonts::ui (11.0f));
        g.drawText ("MIDI in", area.withTrimmedLeft (13.0f), juce::Justification::centredLeft, false);
    }

    auto row = juce::Rectangle<int> (padding, 6, getMidiLightArea().getX() - padding - 12, topRowHeight);
    const auto titleFont = suite::fonts::ui (13.0f, suite::fonts::Weight::semiBold);
    const auto title = getTitleText();
    g.setColour (sample != nullptr ? suite::colours::text : suite::colours::muted);
    g.setFont (titleFont);
    const int titleWidth = juce::jmin (row.getWidth(), static_cast<int> (std::ceil (suite::textWidth (titleFont, title))));
    g.drawText (title, row.removeFromLeft (titleWidth), juce::Justification::centredLeft, true);
    row.removeFromLeft (12);

    const auto detail = getDetailText();
    if (detail.isNotEmpty())
    {
        const auto detailFont = suite::fonts::mono (11.0f);
        g.setColour (suite::colours::muted);
        g.setFont (detailFont);
        const int detailWidth = juce::jmin (row.getWidth(), static_cast<int> (std::ceil (suite::textWidth (detailFont, detail))));
        g.drawText (detail, row.removeFromLeft (detailWidth), juce::Justification::centredLeft, true);
        row.removeFromLeft (16);
    }

    const auto waveformArea = getWaveformArea();
    if (sample == nullptr)
    {
        // Empty state: where to drop a sample, and any error below it.
        const auto dropArea = waveformArea.getUnion (getTimelineArea()).withTrimmedBottom (6);
        auto prompt = dropArea.toFloat().reduced (0.5f);
        g.setColour (dragHover ? hoverColour : suite::colours::border);
        juce::Path outline;
        outline.addRoundedRectangle (prompt, 8.0f);
        juce::Path dashed;
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
        g.fillPath (dashed);

        g.setColour (dragHover ? suite::colours::text : suite::colours::muted);
        g.setFont (suite::fonts::ui (14.0f, suite::fonts::Weight::medium));
        g.drawText (emptyPrompt, dropArea.withTrimmedBottom (error.isNotEmpty() ? 24 : 0), juce::Justification::centred);

        if (error.isNotEmpty())
        {
            g.setColour (errorColour);
            g.setFont (suite::fonts::ui (12.0f));
            g.drawText (error, dropArea.withTrimmedTop (dropArea.getHeight() / 2 + 8).withHeight (20).reduced (12, 0), juce::Justification::centred, true);
        }
        return;
    }

    if (error.isNotEmpty())
    {
        g.setColour (errorColour);
        g.setFont (suite::fonts::ui (12.0f));
        g.drawText (error, row, juce::Justification::centredLeft, true);
    }

    paintSlices (g, waveformArea);
    paintWaveform (g, waveformArea);
    paintTimeline (g, getTimelineArea());
}

void SampleDisplay::paintSlices (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const double length = sample->lengthSeconds();
    if (length <= 0.0)
        return;

    const auto x = [&] (double seconds)
    {
        return static_cast<float> (area.getX()) + static_cast<float> (juce::jlimit (0.0, 1.0, seconds / length)) * static_cast<float> (area.getWidth());
    };
    const auto top = static_cast<float> (area.getY());
    const auto height = static_cast<float> (area.getHeight());

    // The selected pad's slice goes last, on top of any it overlaps.
    for (int i = 0; i < numPads; ++i)
    {
        const int pad = (selectedPad + 1 + i) % numPads;
        const auto& slice = slices[static_cast<size_t> (pad)];
        if (slice.isEmpty() || slice.start >= length)
            continue;

        const bool isSelected = pad == selectedPad;
        const auto colour = padColour (pad);
        const float left = x (slice.start);
        const float right = juce::jmax (left + 1.0f, x (slice.end));
        g.setColour (colour.withAlpha (isSelected ? 0.24f : 0.09f));
        g.fillRect (left, top, right - left, height);
        if (isSelected)
        {
            g.setColour (colour);
            g.fillRect (left, top, 1.5f, height);
            g.fillRect (right - 1.5f, top, 1.5f, height);
        }

        const juce::Rectangle<float> tag (left + 3.0f, top + 3.0f, pad >= 9 ? 18.0f : 13.0f, 13.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (tag, 2.0f);
        g.setColour (suite::colours::background);
        g.setFont (suite::fonts::mono (9.0f, true));
        g.drawText (juce::String (pad + 1), tag, juce::Justification::centred, false);
    }
}

void SampleDisplay::paintWaveform (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const float centre = static_cast<float> (area.getCentreY());
    const float halfHeight = area.getHeight() * 0.5f;

    g.setColour (suite::colours::border);
    g.fillRect (static_cast<float> (area.getX()), centre, static_cast<float> (area.getWidth()), 1.0f);

    g.setColour (waveformColour);
    for (size_t column = 0; column < peaks.size(); ++column)
    {
        const auto [low, high] = peaks[column];
        const float top = centre - juce::jlimit (-1.0f, 1.0f, high) * halfHeight;
        const float bottom = centre - juce::jlimit (-1.0f, 1.0f, low) * halfHeight;
        g.fillRect (static_cast<float> (area.getX()) + static_cast<float> (column), top, 1.0f, juce::jmax (1.0f, bottom - top));
    }

    if (playhead >= 0.0 && sample != nullptr)
    {
        const float x = static_cast<float> (area.getX()) + static_cast<float> (playhead / sample->lengthSeconds()) * static_cast<float> (area.getWidth());
        g.setColour (playheadColour);
        g.fillRect (x - 0.5f, static_cast<float> (area.getY()), 2.0f, static_cast<float> (area.getHeight()));
    }
}

void SampleDisplay::paintTimeline (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const double length = sample->lengthSeconds();
    const auto spacing = chooseTimelineSpacing (length, static_cast<float> (area.getWidth()));
    const float x0 = static_cast<float> (area.getX());
    const float pixelsPerSecond = static_cast<float> (area.getWidth() / length);
    const float baseline = static_cast<float> (area.getY()) + 4.0f;

    g.setColour (suite::colours::border);
    g.fillRect (x0, baseline, static_cast<float> (area.getWidth()), 1.0f);

    const auto labelFont = suite::fonts::mono (10.0f);
    g.setFont (labelFont);
    const int ticksPerLabel = static_cast<int> (std::lround (spacing.label / spacing.tick));
    const int numTicks = static_cast<int> (std::floor (length / spacing.tick + 1.0e-6));
    for (int tick = 0; tick <= numTicks; ++tick)
    {
        const double seconds = tick * spacing.tick;
        const float x = x0 + static_cast<float> (seconds) * pixelsPerSecond;
        const bool labelled = tick % ticksPerLabel == 0;

        g.setColour (labelled ? suite::colours::muted : suite::colours::border.brighter (0.3f));
        g.fillRect (x, baseline, 1.0f, labelled ? 7.0f : 4.0f);

        if (labelled)
        {
            const auto text = juce::String (seconds, spacing.decimals) + "s";
            const float textWidth = suite::textWidth (labelFont, text);
            // Keep the first label inside the card's left edge and the last inside its right edge.
            const float left = juce::jlimit (x0 - 4.0f, static_cast<float> (area.getRight()) - textWidth, x - textWidth * 0.5f);
            g.setColour (suite::colours::muted);
            g.drawText (text, juce::Rectangle<float> (left, baseline + 9.0f, textWidth + 2.0f, 12.0f), juce::Justification::centredLeft, false);
        }
    }
}
}
