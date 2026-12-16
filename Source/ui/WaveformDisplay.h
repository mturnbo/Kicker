#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

#include "Parameters.h"

namespace kicker::ui
{
// Draws the kick for the current settings, plus its pitch sweep. It shows the first 600 ms, or with the
// tail on, enough to reach -60 dB (up to 3.5 s).
// The kick is rendered on the message thread with a private KickVoice; the audio thread is never touched.
class WaveformDisplay : public juce::Component, private juce::Timer
{
public:
    static constexpr double renderSampleRate = 48000.0; // full audio band, for the spectrum display
    static constexpr double defaultLengthSeconds = 0.6;
    static constexpr double maxLengthSeconds = 3.5;
    static double lengthSecondsFor (const KickParams& params);
    double getLengthSeconds() const { return lengthSeconds; }

    explicit WaveformDisplay (std::function<KickParams()> readParams);

    const std::vector<float>& getWaveform() const { return waveform; }
    int getRenderCount() const { return renderCount; }
    void refreshNow();

    // Called by the timer; public so tests can drive time.
    void update (double nowMs);
    void flashPlayhead();

    // Called after every render with the new waveform, so the spectrum display can reuse it.
    std::function<void (const std::vector<float>&, double sampleRate, const KickParams&)> onRendered;

    // The labels drawn on the display, for tests.
    juce::String lengthText() const;
    juce::String pitchText() const;
    juce::String clickText() const;

    void paint (juce::Graphics&) override;

private:
    juce::Rectangle<float> plotArea() const;
    void timerCallback() override;

    std::function<KickParams()> readParams;
    KickParams shownParams;
    double lastRenderMs = -1.0e9;
    int renderCount = 0;
    double playheadStart = -1.0;
    std::vector<float> waveform;
    double lengthSeconds = defaultLengthSeconds;
};
}
