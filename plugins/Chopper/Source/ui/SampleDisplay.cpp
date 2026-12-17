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
constexpr int chipGap = 12;
constexpr int overviewGap = 3;
constexpr int overviewHeight = 9;
constexpr int zoomButtonHeight = 16;
constexpr int zoomButtonWidth = 20;
constexpr int fitButtonWidth = 28;
constexpr float dotSpacing = 6.0f; // pixels between samples before each gets a dot
constexpr double wheelZoomRate = 4.0; // a wheel delta of 0.25 halves or doubles the view
constexpr double wheelScrollRate = 0.5; // a wheel delta of 1 scrolls half a view
constexpr float readoutGap = 10.0f;
constexpr float minLabelSpacing = 36.0f;
constexpr float minTickSpacing = 5.0f;

const juce::Colour waveformColour = suite::colours::text.withAlpha (0.72f);
const juce::Colour errorColour = suite::palette::rose;
const juce::Colour hoverColour = suite::palette::violet;
const juce::Colour playheadColour = suite::palette::teal;

constexpr std::array<TimelineSpacing, 12> spacings { {
    { 0.0001, 0.0005, 4 },
    { 0.0002, 0.001, 3 },
    { 0.0005, 0.0025, 4 },
    { 0.001, 0.005, 3 },
    { 0.002, 0.01, 2 },
    { 0.005, 0.025, 3 },
    { 0.01, 0.05, 2 },
    { 0.02, 0.1, 1 },
    { 0.05, 0.25, 2 },
    { 0.1, 0.5, 1 },
    { 0.2, 1.0, 1 },
    { 0.5, 2.5, 1 },
} };
constexpr size_t defaultSpacing = 9;

// Labels with more decimals are wider, so they need more room.
float minLabelSpacingFor (const TimelineSpacing& spacing)
{
    return minLabelSpacing + 6.0f * static_cast<float> (juce::jmax (0, spacing.decimals - 1));
}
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

ZoomButton::ZoomButton (const juce::String& text, const juce::String& tooltip) : juce::Button (text)
{
    setTooltip (tooltip);
}

void ZoomButton::paintButton (juce::Graphics& g, bool isMouseOverButton, bool isButtonDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (suite::colours::background.withAlpha (isButtonDown ? 0.95f : 0.8f));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (isMouseOverButton && isEnabled() ? suite::colours::muted : suite::colours::border);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);
    g.setColour (isEnabled() ? suite::colours::text : suite::colours::muted.withAlpha (0.5f));
    g.setFont (suite::fonts::ui (11.0f, suite::fonts::Weight::medium));
    g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
}

ChipButton::ChipButton (const juce::String& text) : juce::Button (text)
{
    setClickingTogglesState (true);
}

int ChipButton::getIdealWidth() const
{
    return juce::roundToInt (suite::textWidth (suite::fonts::ui (11.0f, suite::fonts::Weight::medium), getButtonText())) + 22;
}

void ChipButton::paintButton (juce::Graphics& g, bool isMouseOverButton, bool)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const float radius = bounds.getHeight() * 0.5f;
    const bool on = getToggleState();
    const auto accent = suite::palette::teal;

    g.setColour (on ? accent.withAlpha (0.14f) : suite::colours::segmentFill);
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (on ? accent : (isMouseOverButton ? suite::colours::muted : suite::colours::border));
    g.drawRoundedRectangle (bounds, radius, 1.0f);
    g.setColour (on ? accent : suite::colours::muted);
    g.setFont (suite::fonts::ui (11.0f, suite::fonts::Weight::medium));
    g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred, false);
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
           && (spacings[index].label * pixelsPerSecond < minLabelSpacingFor (spacings[index])
               || spacings[index].tick * pixelsPerSecond < minTickSpacing))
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

    snapButton.setToggleState (true, juce::dontSendNotification);
    for (auto* button : { &zoomOutButton, &zoomInButton, &fitButton })
    {
        addChildComponent (button);
        button->setWantsKeyboardFocus (false);
    }
    zoomInButton.onClick = [this] { zoomAround (viewStart + viewLength * 0.5, 0.5); };
    zoomOutButton.onClick = [this] { zoomAround (viewStart + viewLength * 0.5, 2.0); };
    fitButton.onClick = [this] { showWholeSample(); };

    snapButton.setTooltip (juce::String::fromUTF8 ("Slice handles snap to the beats found in the sample. Hold â while dragging to place them freely."));
    addAndMakeVisible (snapButton);
}

void SampleDisplay::setSnapToBeats (bool shouldSnap)
{
    snapButton.setToggleState (shouldSnap, juce::dontSendNotification);
}

float SampleDisplay::xForTime (double seconds) const
{
    const auto area = getWaveformArea().toFloat();
    if (viewLength <= 0.0)
        return area.getX();
    return area.getX() + static_cast<float> ((seconds - viewStart) / viewLength) * area.getWidth();
}

double SampleDisplay::timeForX (float x) const
{
    const auto area = getWaveformArea().toFloat();
    if (area.getWidth() <= 0.0f)
        return viewStart;
    return viewStart + static_cast<double> ((x - area.getX()) / area.getWidth()) * viewLength;
}

double SampleDisplay::getSampleLength() const
{
    return sample != nullptr ? sample->lengthSeconds() : 0.0;
}

bool SampleDisplay::isZoomedIn() const
{
    return sample != nullptr && viewLength < getSampleLength() - 1.0e-9;
}

void SampleDisplay::setView (double start, double length)
{
    const double total = getSampleLength();
    if (total <= 0.0)
    {
        viewStart = 0.0;
        viewLength = 0.0;
        return;
    }
    const double minLength = juce::jmin (total, minViewSamples / sample->originalSampleRate);
    length = juce::jlimit (minLength, total, length);
    start = juce::jlimit (0.0, total - length, start);
    if (juce::exactlyEqual (start, viewStart) && juce::exactlyEqual (length, viewLength))
        return;

    viewStart = start;
    viewLength = length;
    zoomInButton.setEnabled (viewLength > minLength + 1.0e-12);
    zoomOutButton.setEnabled (isZoomedIn());
    fitButton.setEnabled (isZoomedIn());
    rebuildPeaks();
    repaint();
}

void SampleDisplay::zoomAround (double seconds, double factor)
{
    if (sample == nullptr || viewLength <= 0.0)
        return;
    const double minLength = juce::jmin (getSampleLength(), minViewSamples / sample->originalSampleRate);
    const double length = juce::jlimit (minLength, getSampleLength(), viewLength * factor);
    setView (seconds - (seconds - viewStart) * length / viewLength, length);
}

void SampleDisplay::scrollBy (double seconds)
{
    setView (viewStart + seconds, viewLength);
}

void SampleDisplay::showWholeSample()
{
    setView (0.0, getSampleLength());
}

void SampleDisplay::zoomToSelectedSlice()
{
    const auto& slice = slices[static_cast<size_t> (selectedPad)];
    if (sample == nullptr || slice.isEmpty())
        return;
    const double minLength = juce::jmin (getSampleLength(), minViewSamples / sample->originalSampleRate);
    const double length = juce::jmax (minLength, slice.length() * (1.0 + 2.0 * sliceMargin));
    setView ((slice.start + slice.end) * 0.5 - length * 0.5, length);
}

void SampleDisplay::scrollToShowSelectedSlice()
{
    const auto& slice = slices[static_cast<size_t> (selectedPad)];
    if (! isZoomedIn() || slice.isEmpty() || (slice.end > viewStart && slice.start < viewStart + viewLength))
        return;
    setView ((slice.start + slice.end) * 0.5 - viewLength * 0.5, viewLength);
}

juce::Rectangle<int> SampleDisplay::getOverviewArea() const
{
    if (! isZoomedIn())
        return {};
    return getTimelineArea().withY (getTimelineArea().getBottom() + overviewGap).withHeight (overviewHeight);
}

juce::Rectangle<float> SampleDisplay::getOverviewWindow() const
{
    const auto area = getOverviewArea().toFloat();
    const double total = getSampleLength();
    if (area.isEmpty() || total <= 0.0)
        return {};
    const float left = area.getX() + static_cast<float> (viewStart / total) * area.getWidth();
    const float width = juce::jmax (4.0f, static_cast<float> (viewLength / total) * area.getWidth());
    return { left, area.getY(), width, area.getHeight() };
}

std::optional<SliceHandle> SampleDisplay::handleAt (juce::Point<float> point) const
{
    const auto area = getWaveformArea().toFloat();
    if (sample == nullptr || ! area.expanded (handlePixels, 0.0f).contains (point))
        return std::nullopt;
    const auto& slice = slices[static_cast<size_t> (selectedPad)];
    if (slice.isEmpty())
        return std::nullopt;

    const float left = xForTime (slice.start);
    const float right = xForTime (slice.end);
    const float toLeft = std::abs (point.x - left);
    const float toRight = std::abs (point.x - right);
    if (juce::jmin (toLeft, toRight) <= handlePixels)
        return toLeft < toRight ? SliceHandle::start : SliceHandle::end;
    if (point.x > left && point.x < right && area.contains (point))
        return SliceHandle::body;
    return std::nullopt;
}

void SampleDisplay::mouseMove (const juce::MouseEvent& event)
{
    const auto handle = handleAt (event.position);
    if (getOverviewArea().contains (event.getPosition()))
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else if (! handle.has_value())
        setMouseCursor (juce::MouseCursor::NormalCursor);
    else if (*handle == SliceHandle::body)
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void SampleDisplay::mouseDown (const juce::MouseEvent& event)
{
    // The overview strip: grab the view window and drag it, or click elsewhere to centre the view there.
    if (getOverviewArea().contains (event.getPosition()))
    {
        const auto area = getOverviewArea().toFloat();
        const double time = (event.position.x - area.getX()) / area.getWidth() * getSampleLength();
        draggingOverview = true;
        if (getOverviewWindow().contains (event.position))
        {
            overviewGrabOffset = time - viewStart;
        }
        else
        {
            overviewGrabOffset = viewLength * 0.5;
            setView (time - overviewGrabOffset, viewLength);
        }
        return;
    }

    dragging = event.mods.isLeftButtonDown() ? handleAt (event.position) : std::nullopt;
    if (! dragging.has_value())
        return;
    dragOrigin = slices[static_cast<size_t> (selectedPad)];
    dragStartTime = timeForX (event.position.x);
    dragMoved = false;
    lastDragX = event.position.x;
    lastDragMods = event.mods;
}

void SampleDisplay::mouseDrag (const juce::MouseEvent& event)
{
    if (draggingOverview)
    {
        const auto area = getOverviewArea().toFloat();
        if (! area.isEmpty())
            setView ((event.position.x - area.getX()) / area.getWidth() * getSampleLength() - overviewGrabOffset, viewLength);
        return;
    }
    if (! dragging.has_value() || sample == nullptr)
        return;

    lastDragX = event.position.x;
    lastDragMods = event.mods;
    applySliceDrag (lastDragX, lastDragMods);

    // Near the edge of a zoomed-in view, keep scrolling while the mouse stays there.
    const auto area = getWaveformArea().toFloat();
    const bool nearEdge = lastDragX < area.getX() + autoScrollEdge || lastDragX > area.getRight() - autoScrollEdge;
    if (nearEdge && isZoomedIn())
    {
        if (! isTimerRunning())
            startTimerHz (30);
    }
    else
    {
        stopTimer();
    }
}

void SampleDisplay::applySliceDrag (float x, juce::ModifierKeys mods)
{
    const double length = sample->lengthSeconds();
    const double secondsPerPixel = viewLength / juce::jmax (1, getWaveformArea().getWidth());
    const double delta = timeForX (x) - dragStartTime;

    // Beats, and the two ends of the sample, are the snap targets. Command drags freely. The snap distance is
    // in pixels, so it shrinks in time as the view zooms in.
    std::vector<double> targets;
    if (snapButton.getToggleState() && ! mods.isCommandDown())
    {
        targets = sample->onsets;
        targets.push_back (0.0);
        targets.push_back (length);
    }

    const auto moved = dragSlice (dragOrigin, *dragging, delta, length, targets, snapPixels * secondsPerPixel);
    auto& slice = slices[static_cast<size_t> (selectedPad)];
    if (juce::exactlyEqual (moved.start, slice.start) && juce::exactlyEqual (moved.end, slice.end))
        return;
    slice = moved;
    dragMoved = true;
    repaint();
    if (onSliceDragged)
        onSliceDragged (selectedPad, moved);
}

void SampleDisplay::autoScrollStep()
{
    const auto area = getWaveformArea().toFloat();
    float overshoot = 0.0f;
    if (lastDragX < area.getX() + autoScrollEdge)
        overshoot = lastDragX - (area.getX() + autoScrollEdge);
    else if (lastDragX > area.getRight() - autoScrollEdge)
        overshoot = lastDragX - (area.getRight() - autoScrollEdge);

    if (! dragging.has_value() || sample == nullptr || juce::exactlyEqual (overshoot, 0.0f))
    {
        stopTimer();
        return;
    }
    // Faster the further past the edge the mouse is: each step scrolls as many pixels as it's past the edge.
    scrollBy (overshoot * viewLength / juce::jmax (1.0f, area.getWidth()));
    applySliceDrag (lastDragX, lastDragMods);
}

void SampleDisplay::mouseUp (const juce::MouseEvent&)
{
    stopTimer();
    draggingOverview = false;
    if (! dragging.has_value())
        return;
    dragging.reset();
    if (dragMoved && onSliceDragEnded)
        onSliceDragEnded();
}

void SampleDisplay::mouseDoubleClick (const juce::MouseEvent& event)
{
    if (sample == nullptr || ! getWaveformArea().contains (event.getPosition()))
        return;
    if (handleAt (event.position).has_value())
        zoomToSelectedSlice();
    else
        showWholeSample();
}

void SampleDisplay::mouseWheelMove (const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (sample == nullptr)
    {
        Component::mouseWheelMove (event, wheel);
        return;
    }
    if (event.mods.isCommandDown() || event.mods.isCtrlDown())
    {
        zoomAround (timeForX (event.position.x), std::pow (2.0, -wheel.deltaY * wheelZoomRate));
        return;
    }
    const float sideways = ! juce::exactlyEqual (wheel.deltaX, 0.0f) ? wheel.deltaX : (event.mods.isShiftDown() ? wheel.deltaY : 0.0f);
    if (juce::exactlyEqual (sideways, 0.0f))
    {
        Component::mouseWheelMove (event, wheel);
        return;
    }
    scrollBy (-sideways * viewLength * wheelScrollRate);
}

void SampleDisplay::mouseMagnify (const juce::MouseEvent& event, float scaleFactor)
{
    if (scaleFactor > 0.0f)
        zoomAround (timeForX (event.position.x), 1.0 / scaleFactor);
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
    // A drag belongs to the sample it began on: drop it, so nothing of the old sample's slices is written back.
    dragging.reset();
    draggingOverview = false;
    stopTimer();
    sample = std::move (newSample);
    rewindButton.setEnabled (sample != nullptr);
    playButton.setEnabled (sample != nullptr);
    for (auto* button : { &zoomOutButton, &zoomInButton, &fitButton })
        button->setVisible (sample != nullptr);

    // A new sample shows whole.
    viewStart = 0.0;
    viewLength = -1.0; // so setView sees a change
    showWholeSample();
    rebuildOverview();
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
    if (dragging.has_value())
        return;
    const bool selectionChanged = newSelectedPad != selectedPad;
    bool changed = selectionChanged;
    for (size_t pad = 0; pad < slices.size(); ++pad)
        changed = changed || ! juce::exactlyEqual (slices[pad].start, newSlices[pad].start)
               || ! juce::exactlyEqual (slices[pad].end, newSlices[pad].end);
    if (! changed)
        return;
    slices = newSlices;
    selectedPad = newSelectedPad;
    if (selectionChanged)
        scrollToShowSelectedSlice();
    repaint();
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
    const auto beats = sample->onsets.size();
    return juce::String (sample->lengthSeconds(), 2) + " s" + dot
         + juce::String (sample->originalSampleRate / 1000.0, 1) + " kHz" + dot + channels + dot
         + juce::String (beats) + (beats == 1 ? " beat" : " beats");
}

void SampleDisplay::resized()
{
    const int buttonY = (topRowHeight - loadButtonHeight) / 2 + 6;
    loadButton.setBounds (getWidth() - padding - loadButtonWidth, buttonY, loadButtonWidth, loadButtonHeight);
    playButton.setBounds (loadButton.getX() - buttonGap - transportButtonSize, buttonY, transportButtonSize, transportButtonSize);
    rewindButton.setBounds (playButton.getX() - buttonGap - transportButtonSize, buttonY, transportButtonSize, transportButtonSize);
    const int chipWidth = snapButton.getIdealWidth();
    snapButton.setBounds (getMidiLightArea().getX() - chipGap - chipWidth, buttonY, chipWidth, loadButtonHeight);

    // The zoom buttons sit over the waveform's top right corner.
    const auto waveform = getWaveformArea();
    const int zoomY = waveform.getY() + 4;
    fitButton.setBounds (waveform.getRight() - 4 - fitButtonWidth, zoomY, fitButtonWidth, zoomButtonHeight);
    zoomInButton.setBounds (fitButton.getX() - 2 - zoomButtonWidth, zoomY, zoomButtonWidth, zoomButtonHeight);
    zoomOutButton.setBounds (zoomInButton.getX() - 2 - zoomButtonWidth, zoomY, zoomButtonWidth, zoomButtonHeight);

    rebuildOverview();
    rebuildPeaks();
}

void SampleDisplay::rebuildPeaks()
{
    peaks.clear();
    sampleLines.clear();
    sampleDots.clear();
    const auto area = getWaveformArea();
    const int columns = area.getWidth();
    if (sample == nullptr || columns <= 0 || viewLength <= 0.0)
        return;

    const auto& audio = sample->original;
    const int numSamples = audio.getNumSamples();
    const double rate = sample->originalSampleRate;
    const double firstSample = viewStart * rate;
    const double samplesPerColumn = viewLength * rate / columns;

    if (samplesPerColumn >= 1.0)
    {
        peaks.reserve (static_cast<size_t> (columns));
        for (int column = 0; column < columns; ++column)
        {
            const int start = static_cast<int> (firstSample + column * samplesPerColumn);
            const int end = juce::jmax (start + 1, static_cast<int> (firstSample + (column + 1) * samplesPerColumn));
            const auto range = sample->peaks.getRange (audio, start, juce::jmin (end, numSamples));
            peaks.emplace_back (range.getStart(), range.getEnd());
        }
        return;
    }

    // Zoomed in past one sample per pixel: a line through the samples, from just before the view to just after.
    const float centre = static_cast<float> (area.getCentreY());
    const float halfHeight = area.getHeight() * 0.5f;
    const int first = juce::jmax (0, static_cast<int> (std::floor (firstSample)) - 1);
    const int last = juce::jmin (numSamples - 1, static_cast<int> (std::ceil (firstSample + viewLength * rate)) + 1);
    const bool dots = 1.0 / samplesPerColumn >= dotSpacing;
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
    {
        juce::Path line;
        for (int i = first; i <= last; ++i)
        {
            const juce::Point<float> point { xForTime (i / rate), centre - juce::jlimit (-1.0f, 1.0f, audio.getSample (channel, i)) * halfHeight };
            if (i == first)
                line.startNewSubPath (point);
            else
                line.lineTo (point);
            if (dots)
                sampleDots.push_back (point);
        }
        sampleLines.push_back (std::move (line));
    }
}

void SampleDisplay::rebuildOverview()
{
    overviewPeaks.clear();
    const int columns = getTimelineArea().getWidth();
    if (sample == nullptr || columns <= 0)
        return;
    const int numSamples = sample->original.getNumSamples();
    overviewPeaks.reserve (static_cast<size_t> (columns));
    for (int column = 0; column < columns; ++column)
    {
        const int start = static_cast<int> (static_cast<juce::int64> (column) * numSamples / columns);
        const int end = juce::jmax (start + 1, static_cast<int> (static_cast<juce::int64> (column + 1) * numSamples / columns));
        const auto range = sample->peaks.getRange (sample->original, start, juce::jmin (end, numSamples));
        overviewPeaks.emplace_back (range.getStart(), range.getEnd());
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

    // The readout sits right-aligned before the Snap to beats chip; the name and details take what's left.
    const float readoutLeft = paintReadout (g, static_cast<float> (snapButton.getX() - chipGap));
    auto row = juce::Rectangle<int> (padding, 6, juce::jmax (0, static_cast<int> (readoutLeft) - 16 - padding), topRowHeight);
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

    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (waveformArea);
        paintSlices (g, waveformArea);
        paintBeats (g, waveformArea);
        paintWaveform (g, waveformArea);
    }
    {
        // The grips may stick out a little past the waveform's edges.
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (waveformArea.expanded (4, 0));
        paintHandles (g, waveformArea);
    }
    paintTimeline (g, getTimelineArea());
    paintOverview (g, getOverviewArea());
}

void SampleDisplay::paintOverview (juce::Graphics& g, juce::Rectangle<int> area) const
{
    if (area.isEmpty())
        return;

    g.setColour (suite::colours::segmentFill);
    g.fillRoundedRectangle (area.toFloat(), 2.0f);

    const float centre = area.toFloat().getCentreY();
    const float halfHeight = area.getHeight() * 0.5f;
    g.setColour (waveformColour.withAlpha (0.35f));
    for (size_t column = 0; column < overviewPeaks.size(); ++column)
    {
        const auto [low, high] = overviewPeaks[column];
        const float top = centre - juce::jlimit (-1.0f, 1.0f, high) * halfHeight;
        const float bottom = centre - juce::jlimit (-1.0f, 1.0f, low) * halfHeight;
        g.fillRect (static_cast<float> (area.getX()) + static_cast<float> (column), top, 1.0f, juce::jmax (1.0f, bottom - top));
    }

    const auto window = getOverviewWindow();
    g.setColour (playheadColour.withAlpha (0.18f));
    g.fillRoundedRectangle (window, 2.0f);
    g.setColour (playheadColour);
    g.drawRoundedRectangle (window.reduced (0.5f), 2.0f, 1.0f);
}

juce::StringArray SampleDisplay::getReadout() const
{
    if (sample == nullptr)
        return {};
    const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
    const auto& slice = slices[static_cast<size_t> (selectedPad)];
    juce::StringArray parts { "PAD " + juce::String (selectedPad + 1) + dot + noteNameForPad (selectedPad) };
    if (slice.isEmpty())
    {
        parts.add ("empty");
        return parts;
    }
    // Milliseconds while zoomed in, for fine tuning.
    const int decimals = isZoomedIn() ? 3 : 2;
    parts.add (juce::String (slice.start, decimals) + juce::String::fromUTF8 (" s \xe2\x86\x92 ") + juce::String (slice.end, decimals) + " s");
    parts.add (juce::String (slice.length(), decimals) + " s");
    return parts;
}

float SampleDisplay::paintReadout (juce::Graphics& g, float right) const
{
    const auto parts = getReadout();
    if (parts.isEmpty())
        return right;

    const auto colour = padColour (selectedPad);
    const bool empty = slices[static_cast<size_t> (selectedPad)].isEmpty();
    const auto font = suite::fonts::mono (11.0f);
    const auto strong = suite::fonts::mono (11.0f, true);
    float x = right;
    for (int i = parts.size(); --i >= 0;)
    {
        const auto& part = parts[i];
        const auto& partFont = i == 0 ? strong : font;
        const float width = std::ceil (suite::textWidth (partFont, part)) + 1.0f;
        x -= width;
        g.setColour (empty && i > 0 ? suite::colours::muted : colour);
        g.setFont (partFont);
        g.drawText (part, juce::Rectangle<float> (x, 6.0f, width, static_cast<float> (topRowHeight)), juce::Justification::centredLeft, false);
        if (i > 0)
            x -= readoutGap;
    }
    return x;
}

void SampleDisplay::paintBeats (juce::Graphics& g, juce::Rectangle<int> area) const
{
    g.setColour (suite::colours::text.withAlpha (0.16f));
    for (const auto onset : sample->onsets)
        if (onset >= viewStart && onset <= viewStart + viewLength)
            g.fillRect (xForTime (onset) - 0.5f, static_cast<float> (area.getY()), 1.0f, static_cast<float> (area.getHeight()));
}

void SampleDisplay::paintHandles (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto& slice = slices[static_cast<size_t> (selectedPad)];
    if (slice.isEmpty())
        return;

    const auto colour = padColour (selectedPad);
    const float centre = static_cast<float> (area.getCentreY());
    for (const float x : { xForTime (slice.start), xForTime (slice.end) })
    {
        const juce::Rectangle<float> grip (x - 3.5f, centre - 10.0f, 7.0f, 20.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (grip, 2.0f);
        g.setColour (suite::colours::background.withAlpha (0.6f));
        g.fillRect (grip.getCentreX() - 1.5f, centre - 5.0f, 1.0f, 10.0f);
        g.fillRect (grip.getCentreX() + 0.5f, centre - 5.0f, 1.0f, 10.0f);
    }
}

void SampleDisplay::paintSlices (juce::Graphics& g, juce::Rectangle<int> area) const
{
    const auto top = static_cast<float> (area.getY());
    const auto height = static_cast<float> (area.getHeight());
    const double viewEnd = viewStart + viewLength;

    // The selected pad's slice goes last, on top of any it overlaps.
    for (int i = 0; i < numPads; ++i)
    {
        const int pad = (selectedPad + 1 + i) % numPads;
        const auto& slice = slices[static_cast<size_t> (pad)];
        if (slice.isEmpty() || slice.end < viewStart || slice.start > viewEnd)
            continue;

        const bool isSelected = pad == selectedPad;
        const auto colour = padColour (pad);
        const float left = xForTime (slice.start);
        const float right = juce::jmax (left + 1.0f, xForTime (slice.end));
        g.setColour (colour.withAlpha (isSelected ? 0.24f : 0.09f));
        g.fillRect (left, top, right - left, height);
        if (isSelected)
        {
            g.setColour (colour);
            g.fillRect (left, top, 1.5f, height);
            g.fillRect (right - 1.5f, top, 1.5f, height);
        }

        // The tag stays in view when the slice starts off the left edge.
        const float tagLeft = juce::jmax (left, static_cast<float> (area.getX()));
        const juce::Rectangle<float> tag (tagLeft + 3.0f, top + 3.0f, pad >= 9 ? 18.0f : 13.0f, 13.0f);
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
    for (const auto& line : sampleLines)
        g.strokePath (line, juce::PathStrokeType (1.25f));
    for (const auto& dot : sampleDots)
        g.fillEllipse (dot.x - 1.75f, dot.y - 1.75f, 3.5f, 3.5f);

    if (playhead >= 0.0 && sample != nullptr)
    {
        const float x = xForTime (playhead);
        g.setColour (playheadColour);
        g.fillRect (x - 0.5f, static_cast<float> (area.getY()), 2.0f, static_cast<float> (area.getHeight()));
    }
}

void SampleDisplay::paintTimeline (juce::Graphics& g, juce::Rectangle<int> area) const
{
    if (viewLength <= 0.0)
        return;
    const auto spacing = chooseTimelineSpacing (viewLength, static_cast<float> (area.getWidth()));
    const float x0 = static_cast<float> (area.getX());
    const float baseline = static_cast<float> (area.getY()) + 4.0f;

    g.setColour (suite::colours::border);
    g.fillRect (x0, baseline, static_cast<float> (area.getWidth()), 1.0f);

    const auto labelFont = suite::fonts::mono (10.0f);
    g.setFont (labelFont);
    const auto ticksPerLabel = static_cast<juce::int64> (std::llround (spacing.label / spacing.tick));
    const auto firstTick = static_cast<juce::int64> (std::ceil (viewStart / spacing.tick - 1.0e-6));
    const auto lastTick = static_cast<juce::int64> (std::floor ((viewStart + viewLength) / spacing.tick + 1.0e-6));
    for (auto tick = firstTick; tick <= lastTick; ++tick)
    {
        const double seconds = static_cast<double> (tick) * spacing.tick;
        const float x = xForTime (seconds);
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
