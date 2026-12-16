#pragma once

#include <suite_ui/suite_ui.h>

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

// The display card: file name and details, the Load sample button, the waveform and its timeline.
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
    double getPlayhead() const { return playhead; }

    juce::TextButton& getLoadButton() { return loadButton; }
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

    juce::TextButton loadButton { juce::String::fromUTF8 ("Load sample\xe2\x80\xa6") };
    std::shared_ptr<const Sample> sample;
    std::vector<std::pair<float, float>> peaks; // min and max of each column of the waveform area
    juce::String error;
    bool loading = false;
    bool dragHover = false;
    double playhead = -1.0;
};
}
