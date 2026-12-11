#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

#include "Parameters.h"

namespace kicker::ui
{
// Draws the first 600 ms of the kick for the current settings, plus its pitch sweep.
// The kick is rendered on the message thread with a private KickVoice; the audio thread is never touched.
class WaveformDisplay : public juce::Component, private juce::Timer
{
public:
    static constexpr double renderSampleRate = 24000.0;
    static constexpr double lengthSeconds = 0.6;

    explicit WaveformDisplay (std::function<KickParams()> readParams);

    const std::vector<float>& getWaveform() const { return waveform; }
    int getRenderCount() const { return renderCount; }
    void refreshNow();

    // Called by the timer; public so tests can drive time.
    void update (double nowMs);
    void flashPlayhead();

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    std::function<KickParams()> readParams;
    KickParams shownParams;
    double lastRenderMs = -1.0e9;
    int renderCount = 0;
    double playheadStart = -1.0;
    std::vector<float> waveform;
};
}
