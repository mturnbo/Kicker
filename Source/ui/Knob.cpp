#include "ui/Knob.h"

#include "ui/KickerLookAndFeel.h"

namespace kicker::ui
{
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& displayName)
    : parameterId (id),
      parameter (*state.getParameter (id)),
      attachment (state, id, slider)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (200);
    slider.setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    slider.setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
    slider.setPopupMenuEnabled (false);
    slider.setTitle (displayName);
    slider.onValueChange = [this] { updateValueText(); };
    addAndMakeVisible (slider);

    nameLabel.setText (displayName, juce::dontSendNotification);
    nameLabel.setFont (font (sizes::labelFont, true));
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    valueLabel.setFont (font (sizes::valueFont));
    valueLabel.setColour (juce::Label::textColourId, colours::muted);
    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setEditable (false, true, false);
    valueLabel.onTextChange = [this]
    {
        parameter.setValueNotifyingHost (parameter.getValueForText (valueLabel.getText()));
        updateValueText();
    };
    addAndMakeVisible (valueLabel);

    updateValueText();
}

void Knob::resized()
{
    auto area = getLocalBounds();
    slider.setBounds (area.removeFromTop (sizes::knobDiameter).withSizeKeepingCentre (sizes::knobDiameter, sizes::knobDiameter));
    area.removeFromTop (4);
    nameLabel.setBounds (area.removeFromTop (16));
    valueLabel.setBounds (area.removeFromTop (15));
}

void Knob::updateValueText()
{
    // Read the slider rather than the parameter: this runs before the attachment has updated it.
    const auto normalised = parameter.convertTo0to1 (static_cast<float> (slider.getValue()));
    valueLabel.setText (parameter.getText (normalised, 32), juce::dontSendNotification);
}
}
