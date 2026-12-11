#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace kicker::ui
{
// Rotary knob with its name and value text below, attached to one host parameter.
// Double-click the knob to reset, Shift-drag for fine adjustment, double-click the value to type one.
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& parameterId, const juce::String& displayName);

    const juce::String& getParameterId() const { return parameterId; }
    juce::Slider& getSlider() { return slider; }
    juce::Label& getValueLabel() { return valueLabel; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateValueText();

    juce::String parameterId;
    juce::RangedAudioParameter& parameter;
    juce::Slider slider;
    juce::Label nameLabel;
    juce::Label valueLabel;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};
}
