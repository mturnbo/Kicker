#pragma once

#include <suite_ui/suite_ui.h>

#include <optional>

#include "Pads.h"
#include "Sample.h"

namespace chopper::ui
{
// Tick and label spacing for the timeline under the waveform, in seconds.
struct TimelineSpacing
{
    double tick = 0.1;
    double label = 0.5;
    int decimals = 1; // in the labels
};

// 0.1 s ticks and 0.5 s labels by default; finer for short samples or a zoomed-in view (down to 0.1 ms ticks),
// coarser when labels would crowd. lengthSeconds is how much the timeline shows.
TimelineSpacing chooseTimelineSpacing (double lengthSeconds, float widthPixels);

// A square transport button in the display's top row, drawn with a path icon in the suite's button style.
class TransportButton : public juce::Button
{
public:
    enum class Kind
    {
        rewind,
        playPause
    };

    explicit TransportButton (Kind);

    // For playPause: shows the pause icon (and is named Pause) while playing.
    void setShowsPause (bool);
    bool showsPause() const { return pauseShown; }

    void paintButton (juce::Graphics&, bool isMouseOverButton, bool isButtonDown) override;

private:
    Kind kind;
    bool pauseShown = false;
};

// A small text button for the zoom controls over the waveform: "−", "+" and "Fit".
class ZoomButton : public juce::Button
{
public:
    ZoomButton (const juce::String& text, const juce::String& tooltip);
    void paintButton (juce::Graphics&, bool isMouseOverButton, bool isButtonDown) override;
};

// A toggle in a rounded chip: teal when on, like the design's "Snap to beats".
class ChipButton : public juce::Button
{
public:
    explicit ChipButton (const juce::String& text);
    int getIdealWidth() const;
    void paintButton (juce::Graphics&, bool isMouseOverButton, bool isButtonDown) override;
};

// The display card: file name and details, the selected pad's slice readout, the Snap to beats chip, the
// transport (MIDI-in light, Rewind, Play/Pause), the Load sample button, the waveform with the pads' slices and
// the beats, and the timeline. The selected pad's slice has handles: drag an edge to move it, or the middle to
// move the whole slice. Edges snap to beats while Snap to beats is on, unless Command is held.
//
// The waveform zooms (pinch, Command-scroll, or the − / + / Fit buttons over it) from the whole sample down to
// 64 samples across, and scrolls (a sideways swipe, Shift-scroll, or the overview strip under the timeline,
// shown while zoomed in). Double-clicking the selected slice frames it; double-clicking elsewhere fits the whole
// sample. Dragging a handle near the edge of the view scrolls it. The view isn't saved: a new sample shows whole.
//
// With no sample it shows where to drop one. The waveform is drawn from min/max peaks per pixel column, worked
// out from the sample's peak cache when the sample, the size or the view changes rather than on every paint;
// zoomed in past one sample per pixel it's drawn as a line through the samples, with a dot on each when they're
// far enough apart.
class SampleDisplay : public juce::Component,
                      private juce::Timer
{
public:
    SampleDisplay();

    void setSample (std::shared_ptr<const Sample>);
    void setError (const juce::String&);
    void setLoading (bool);
    void setDragHover (bool);
    void setPlayhead (double seconds); // negative hides it
    void setPlaying (bool);            // the Play button shows Pause while playing
    void setMidiLit (bool);
    // The pads' slices, shaded in pad colours with numbered tags; the selected pad's is brighter, with handles.
    // Ignored while a slice is being dragged, so the drag isn't fought by the timer.
    void setSlices (const Slices&, int selectedPad);
    void setSnapToBeats (bool);
    bool isSnappingToBeats() const { return snapButton.getToggleState(); }

    // Called while the selected pad's slice is dragged, and once when the drag ends.
    std::function<void (int pad, Slice)> onSliceDragged;
    std::function<void()> onSliceDragEnded;

    // What a press at a point in the display would drag, if anything.
    std::optional<SliceHandle> handleAt (juce::Point<float>) const;
    float xForTime (double seconds) const;
    double timeForX (float x) const;

    // The part of the sample the waveform shows, in seconds. setView keeps it inside the sample and at least
    // minViewSamples long.
    void setView (double start, double length);
    double getViewStart() const { return viewStart; }
    double getViewLength() const { return viewLength; }
    bool isZoomedIn() const;
    // Zooms by a factor (below 1 zooms in) keeping the given time under the same x.
    void zoomAround (double seconds, double factor);
    void scrollBy (double seconds);
    void zoomToSelectedSlice(); // with a margin of a tenth of the slice on each side
    void showWholeSample();
    static constexpr int minViewSamples = 64;
    static constexpr double sliceMargin = 0.1;
    juce::Rectangle<int> getOverviewArea() const; // the strip under the timeline; empty unless zoomed in
    ZoomButton& getZoomInButton() { return zoomInButton; }
    ZoomButton& getZoomOutButton() { return zoomOutButton; }
    ZoomButton& getFitButton() { return fitButton; }
    // Zoomed in past one sample per pixel, the waveform is a line through the samples (one path per channel).
    bool isShowingSamples() const { return ! sampleLines.empty(); }
    // One step of scrolling while a handle is dragged past the edge of the view. Runs on a timer; public for tests.
    void autoScrollStep();
    static constexpr float autoScrollEdge = 16.0f; // pixels inside the waveform's edges where scrolling starts
    // The readout for the selected pad: "PAD 6 · F1", "2.50 s → 3.00 s", "0.50 s" (or "empty").
    juce::StringArray getReadout() const;
    ChipButton& getSnapButton() { return snapButton; }
    static constexpr float snapPixels = 8.0f;
    static constexpr float handlePixels = 6.0f;
    const Slices& getSlices() const { return slices; }
    const std::shared_ptr<const Sample>& getSample() const { return sample; }
    int getSelectedPad() const { return selectedPad; }
    double getPlayhead() const { return playhead; }

    juce::TextButton& getLoadButton() { return loadButton; }
    TransportButton& getPlayButton() { return playButton; }
    TransportButton& getRewindButton() { return rewindButton; }
    bool isMidiLit() const { return midiLit; }
    const std::vector<std::pair<float, float>>& getPeaks() const { return peaks; }
    juce::Rectangle<int> getWaveformArea() const;
    juce::Rectangle<int> getTimelineArea() const;
    juce::String getTitleText() const;
    juce::String getDetailText() const;
    juce::String getErrorText() const { return error; }
    bool isShowingEmptyPrompt() const { return sample == nullptr; }

    static const juce::String emptyPrompt;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float scaleFactor) override;

private:
    void timerCallback() override { autoScrollStep(); }
    void applySliceDrag (float x, juce::ModifierKeys);
    void scrollToShowSelectedSlice();
    void paintOverview (juce::Graphics&, juce::Rectangle<int> area) const;
    juce::Rectangle<float> getOverviewWindow() const;
    double getSampleLength() const;
    void paintBeats (juce::Graphics&, juce::Rectangle<int> area) const;
    void paintHandles (juce::Graphics&, juce::Rectangle<int> area) const;
    float paintReadout (juce::Graphics&, float right) const; // returns its left edge
    void rebuildPeaks();
    void rebuildOverview();
    void paintWaveform (juce::Graphics&, juce::Rectangle<int> area) const;
    void paintTimeline (juce::Graphics&, juce::Rectangle<int> area) const;
    void paintSlices (juce::Graphics&, juce::Rectangle<int> area) const;

    juce::Rectangle<int> getMidiLightArea() const;

    juce::TextButton loadButton { juce::String::fromUTF8 ("Load sample\xe2\x80\xa6") };
    TransportButton rewindButton { TransportButton::Kind::rewind };
    TransportButton playButton { TransportButton::Kind::playPause };
    ChipButton snapButton { "Snap to beats" };
    ZoomButton zoomOutButton { juce::String::fromUTF8 ("\xe2\x88\x92"), "Zoom out" };
    ZoomButton zoomInButton { "+", "Zoom in" };
    ZoomButton fitButton { "Fit", "Show the whole sample" };
    std::optional<SliceHandle> dragging;
    Slice dragOrigin;
    double dragStartTime = 0.0;
    float lastDragX = 0.0f;
    juce::ModifierKeys lastDragMods;
    bool dragMoved = false;
    bool draggingOverview = false;
    double overviewGrabOffset = 0.0; // seconds from the view's start to where the overview window was grabbed
    double viewStart = 0.0;
    double viewLength = 0.0;
    std::vector<juce::Path> sampleLines;      // per channel, when zoomed in past one sample per pixel
    std::vector<juce::Point<float>> sampleDots; // when samples are at least dotSpacing apart
    std::vector<std::pair<float, float>> overviewPeaks; // the whole sample, for the overview strip
    bool midiLit = false;
    std::shared_ptr<const Sample> sample;
    std::vector<std::pair<float, float>> peaks; // min and max of each column of the waveform area
    juce::String error;
    bool loading = false;
    bool dragHover = false;
    double playhead = -1.0;
    Slices slices {};
    int selectedPad = 0;
};
}
