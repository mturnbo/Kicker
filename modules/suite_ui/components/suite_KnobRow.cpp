namespace suite
{
namespace
{
constexpr int textGap = 8;       // between the knob and its name
constexpr int lineHeight = 16;
constexpr int valueEditPad = 3;  // the outline drawn round a value while it is typed into
}

KnobRow::KnobRow (juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& displayName,
                  juce::Colour accentColour)
    : parameterId (id),
      parameter (*state.getParameter (id)),
      accent (accentColour),
      attachment (state, id, slider)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (200);
    slider.setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    slider.setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
    slider.setPopupMenuEnabled (false);
    slider.setWantsKeyboardFocus (false);
    slider.setTitle (displayName);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.onValueChange = [this] { updateValueText(); };
    addAndMakeVisible (slider);

    nameLabel.setText (displayName, juce::dontSendNotification);
    nameLabel.setFont (fonts::ui (12.0f, fonts::Weight::medium));
    nameLabel.setColour (juce::Label::textColourId, colours::text);
    nameLabel.setJustificationType (juce::Justification::bottomLeft);
    nameLabel.setBorderSize ({});
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    valueLabel.setFont (fonts::mono (11.0f));
    valueLabel.setColour (juce::Label::textColourId, accent);
    valueLabel.setColour (juce::Label::textWhenEditingColourId, colours::text);
    valueLabel.setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
    valueLabel.setJustificationType (juce::Justification::centredLeft);
    valueLabel.setEditable (false, true, false);
    valueLabel.setBorderSize ({});
    // The outline while typing is drawn by paint(), so the label and its editor stay transparent.
    valueLabel.setColour (juce::Label::backgroundWhenEditingColourId, juce::Colours::transparentBlack);
    valueLabel.setColour (juce::Label::outlineWhenEditingColourId, juce::Colours::transparentBlack);
    valueLabel.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    valueLabel.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    valueLabel.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    valueLabel.onEditorShow = [this] { repaint(); };
    valueLabel.onEditorHide = [this]
    {
        repaint();
        // Hand keys back to the host (e.g. Live's computer MIDI keyboard) once typing is done.
        if (auto* top = getTopLevelComponent())
            top->unfocusAllComponents();
    };
    valueLabel.onTextChange = [this]
    {
        // A complete gesture, so hosts record the typed value into automation.
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost (parameter.getValueForText (valueLabel.getText()));
        parameter.endChangeGesture();
        updateValueText();
    };
    addAndMakeVisible (valueLabel);

    updateValueText();
}

void KnobRow::resized()
{
    auto area = getLocalBounds();
    slider.setBounds (area.removeFromLeft (sizes::knobDiameter).withSizeKeepingCentre (sizes::knobDiameter, sizes::knobDiameter));
    area.removeFromLeft (textGap);
    auto text = area.withSizeKeepingCentre (area.getWidth(), lineHeight * 2 + 2);
    nameLabel.setBounds (text.removeFromTop (lineHeight));
    text.removeFromTop (2);
    valueLabel.setBounds (text);
}

void KnobRow::paint (juce::Graphics& g)
{
    if (! valueLabel.isBeingEdited())
        return;

    const auto field = valueLabel.getBounds().toFloat().expanded (valueEditPad, 1.0f).reduced (0.5f);
    g.setColour (colours::background);
    g.fillRoundedRectangle (field, 4.0f);
    g.setColour (accent);
    g.drawRoundedRectangle (field, 4.0f, 1.0f);
}

void KnobRow::updateValueText()
{
    // Read the slider rather than the parameter: this runs before the attachment has updated it.
    const auto normalised = parameter.convertTo0to1 (static_cast<float> (slider.getValue()));
    valueLabel.setText (parameter.getText (normalised, 32), juce::dontSendNotification);
}
}
