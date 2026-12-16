#pragma once

#include <suite_ui/suite_ui.h>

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

// The display card: file name and details, the transport (MIDI-in light, Rewind, Play/Pause), the Load sample
// button, the waveform and its timeline.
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
    // The pads' slices, shaded in pad colours with numbered tags; the selected pad's is brighter and edged.
    void setSlices (const Slices&, int selectedPad);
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

private:
    void rebuildPeaks();
    void paintWaveform (juce::Graphics&, juce::Rectangle<int> area) const;
    void paintTimeline (juce::Graphics&, juce::Rectangle<int> area) const;
    void paintSlices (juce::Graphics&, juce::Rectangle<int> area) const;

    juce::Rectangle<int> getMidiLightArea() const;

    juce::TextButton loadButton { juce::String::fromUTF8 ("Load sample\xe2\x80\xa6") };
    TransportButton rewindButton { TransportButton::Kind::rewind };
    TransportButton playButton { TransportButton::Kind::playPause };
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
