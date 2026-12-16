#pragma once

namespace suite
{
// Full-width bar under the modules: a stripe of the plug-in's module colours, a round play button, a title
// and hint, and a MIDI-in dot. Click anywhere on it to call onPlay.
// The play button lights on every hit (flashPlay); the MIDI-in dot only for notes from the host (flashMidi),
// so it shows whether MIDI is reaching the plug-in.
class PlayBar : public juce::Component, private juce::Timer
{
public:
    PlayBar (const juce::String& title, const juce::String& hint);

    void setStripeColours (std::vector<juce::Colour>);
    void setDotColour (juce::Colour);
    void flashPlay(); // light the play button briefly, for any hit
    void flashMidi(); // light the MIDI-in dot briefly, for incoming notes only
    bool isPlayLit() const;
    bool isMidiLit() const;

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
    double playLitUntil = 0.0;
    double midiLitUntil = 0.0;
    bool pressed = false;
};
}
