#pragma once

namespace suite
{
// A 40 px ring knob with its name and value to the right, attached to one host parameter.
// Double-click the knob to reset, Shift-drag for fine control, double-click the value to type one.
class KnobRow : public juce::Component
{
public:
    static constexpr int height = sizes::knobDiameter;

    KnobRow (juce::AudioProcessorValueTreeState& state, const juce::String& parameterId,
             const juce::String& displayName, juce::Colour accent);

    const juce::String& getParameterId() const { return parameterId; }
    juce::Slider& getSlider() { return slider; }
    juce::Label& getNameLabel() { return nameLabel; }
    juce::Label& getValueLabel() { return valueLabel; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateValueText();

    juce::String parameterId;
    juce::RangedAudioParameter& parameter;
    juce::Colour accent;
    juce::Slider slider;
    juce::Label nameLabel;
    juce::Label valueLabel;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};
}
