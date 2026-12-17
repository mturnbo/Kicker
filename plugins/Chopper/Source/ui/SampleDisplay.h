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

// 0.1 s ticks and 0.5 s labels by default; finer for short samples, coarser when labels would crowd.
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
// With no sample it shows where to drop one. The waveform is drawn from min/max peaks per pixel column,
// worked out when the sample or the size changes rather than on every paint.
class SampleDisplay : public juce::Component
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
    // The readout for the selected pad: "PAD 6 · F1", "2.50 s → 3.00 s", "0.50 s" (or "empty").
    juce::StringArray getReadout() const;
    ChipButton& getSnapButton() { return snapButton; }
    static constexpr float snapPixels = 8.0f;
    static constexpr float handlePixels = 6.0f;
    const Slices& getSlices() const { return slices; }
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

private:
    void paintBeats (juce::Graphics&, juce::Rectangle<int> area) const;
    void paintHandles (juce::Graphics&, juce::Rectangle<int> area) const;
    float paintReadout (juce::Graphics&, float right) const; // returns its left edge
    void rebuildPeaks();
    void paintWaveform (juce::Graphics&, juce::Rectangle<int> area) const;
    void paintTimeline (juce::Graphics&, juce::Rectangle<int> area) const;
    void paintSlices (juce::Graphics&, juce::Rectangle<int> area) const;

    juce::Rectangle<int> getMidiLightArea() const;

    juce::TextButton loadButton { juce::String::fromUTF8 ("Load sample\xe2\x80\xa6") };
    TransportButton rewindButton { TransportButton::Kind::rewind };
    TransportButton playButton { TransportButton::Kind::playPause };
    ChipButton snapButton { "Snap to beats" };
    std::optional<SliceHandle> dragging;
    Slice dragOrigin;
    float dragStartX = 0.0f;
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
