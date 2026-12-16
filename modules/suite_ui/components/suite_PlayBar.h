#pragma once

namespace suite
{
// Full-width bar under the modules: a stripe of the plug-in's module colours, a round play button, a title
// and hint, and a MIDI-in dot that lights on every note. Click anywhere on it to call onPlay.
class PlayBar : public juce::Component, private juce::Timer
{
public:
    PlayBar (const juce::String& title, const juce::String& hint);

    void setStripeColours (std::vector<juce::Colour>);
    void setDotColour (juce::Colour);
    void flash(); // light the MIDI dot briefly
    bool isLit() const;

    std::function<void()> onPlay;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    juce::String title;
    juce::String hint;
    std::vector<juce::Colour> stripe;
    juce::Colour dot = palette::teal;
    double litUntil = 0.0;
    bool pressed = false;
};
}
