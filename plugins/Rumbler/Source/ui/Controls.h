#pragma once

#include <suite_ui/suite_ui.h>

#include <array>
#include <memory>

class RumblerAudioProcessor;

namespace rumbler::ui
{
// The layer's Level in its title row: "Level", an 84 px fader, the value in dB. Double-click resets it.
class LevelControl : public juce::Component
{
public:
    static constexpr int width = 30 + 8 + 84 + 8 + 52;

    LevelControl (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, juce::Colour accent);

    juce::Slider& getSlider() { return fader; }
    juce::String getValueText() const { return valueText; }
    const juce::String& getParameterId() const { return parameterId; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Fader : public juce::Slider
    {
    public:
        explicit Fader (juce::Colour accentColour) : accent (accentColour) {}
        void paint (juce::Graphics&) override;

    private:
        juce::Colour accent;
    };

    juce::String parameterId;
    juce::RangedAudioParameter& parameter;
    juce::Colour accent;
    Fader fader;
    juce::String valueText;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

// A four-part envelope: its name, then 26 px knobs for A, D, S and R with their letters below. The value shows
// while dragging and in the tooltip. Double-click a knob to reset it.
class EnvelopeGroup : public juce::Component
{
public:
    static constexpr int height = 58;

    EnvelopeGroup (juce::AudioProcessorValueTreeState&, const juce::String& name, const std::array<const char*, 4>& parameterIds,
                   juce::Colour accent);

    juce::Slider& getKnob (int index) { return *knobs[static_cast<size_t> (index)]; }
    const juce::String& getParameterId (int index) const { return ids[static_cast<size_t> (index)]; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String name;
    std::array<juce::String, 4> ids;
    std::array<std::unique_ptr<juce::Slider>, 4> knobs;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 4> attachments;
};

// The Squelch lane's live box: the note playing, and lights for Accent and Slide.
class ActivityBox : public juce::Component, private juce::Timer
{
public:
    explicit ActivityBox (RumblerAudioProcessor&);

    juce::String getNoteText() const { return noteText; }
    bool isAccentLit() const { return accent; }
    bool isSlideLit() const { return slide; }
    void refresh(); // reads the processor now; the timer calls it 30 times a second

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { refresh(); }

    RumblerAudioProcessor& processor;
    juce::String noteText { "-" };
    bool sounding = false;
    bool accent = false;
    bool slide = false;
};

// A short muted line of text, for notes inside a card.
class Note : public juce::Component
{
public:
    explicit Note (const juce::String& text);
    const juce::String& getText() const { return text; }
    void paint (juce::Graphics&) override;

private:
    juce::String text;
};

// A small button for a title row that opens a settings panel: three dots in a box the size of a Mute button.
class TitleButton : public juce::Button
{
public:
    static constexpr int width = 22;

    TitleButton (const juce::String& name, const juce::String& tooltip, juce::Colour accent);
    void paintButton (juce::Graphics&, bool isMouseOverButton, bool isButtonDown) override;

private:
    juce::Colour accent;
};

// Note name with octave, C4 = middle C (MIDI 60). "-" for no note.
juce::String midiNoteName (int note);
}
