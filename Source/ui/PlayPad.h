#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace kicker::ui
{
// Click to audition a full-velocity kick. Lights up briefly on every hit, clicked or from MIDI.
class PlayPad : public juce::Component, private juce::Timer
{
public:
    std::function<void()> onPlay;

    PlayPad();
    void flash();
    bool isLit() const { return litUntil > juce::Time::getMillisecondCounterHiRes(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    double litUntil = 0.0;
};
}
