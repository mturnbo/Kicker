#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

#include "ui/Spectrum.h"

namespace kicker::ui
{
// Draws the spectrum of the kick the waveform display last rendered, on a log axis from 20 Hz to 20 kHz,
// normalised to 0 dB at the loudest bin, with the settled fundamental marked. All the work happens in setSignal()
// and resized(); paint() only draws the prepared paths.
class SpectrumDisplay : public juce::Component
{
public:
    static constexpr double minHz = 20.0;
    static constexpr double maxHz = 20000.0;
    static constexpr float floorDb = -60.0f;

    SpectrumDisplay();

    void setSignal (const std::vector<float>& signal, double sampleRate, const KickParams& params);

    double getFundamentalHz() const { return fundamental; }
    const Spectrum& getSpectrum() const { return spectrum; }
    int getPrepareCount() const { return prepareCount; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Rectangle<float> plotArea() const;
    float xForHz (double hz) const;
    void preparePaths();

    Spectrum spectrum;
    double fundamental = 0.0;
    juce::String readout;
    juce::Path curve;
    juce::Path fill;
    juce::Point<float> marker;
    int prepareCount = 0;
};
}
