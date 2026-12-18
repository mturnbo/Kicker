#pragma once

#include <juce_dsp/juce_dsp.h>
#include <suite_ui/suite_ui.h>

#include <array>
#include <vector>

class RumblerAudioProcessor;

namespace rumbler::ui
{
// The panel under the header: a scope of the output and each layer on the left (with a legend), and a
// 30-band spectrum of the output on the right. A 30 Hz timer copies the processor's latest audio, prepares the
// paths and bars, and repaints; paint() only draws them.
class OutputDisplay : public juce::Component, private juce::Timer
{
public:
    static constexpr int numBars = 30;
    static constexpr int spectrumWidth = 210;
    static constexpr int scopeSamples = 2048;
    static constexpr int fftOrder = 11;

    explicit OutputDisplay (RumblerAudioProcessor&);

    // Reads the processor and prepares the drawing now; the timer calls it.
    void refresh();

    // Bar heights 0..1, lowest band first.
    const std::array<float, numBars>& getBars() const { return bars; }
    bool isSilent() const { return silent; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { refresh(); }
    juce::Rectangle<float> scopeArea() const;
    juce::Rectangle<float> spectrumArea() const;
    void prepareScope();
    void prepareSpectrum();

    RumblerAudioProcessor& processor;
    std::array<std::vector<float>, 4> audio; // mix, Squelch, Body, Sub; newest scopeSamples
    std::array<juce::Path, 4> paths;
    std::array<float, numBars> bars {};
    std::array<float, numBars> barColourBand {};
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { static_cast<size_t> (1 << fftOrder), juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> fftData;
    bool silent = true;
};
}
