#include "ui/Controls.h"

#include "PluginProcessor.h"

namespace rumbler::ui
{
namespace
{
constexpr int labelWidth = 30;
constexpr int faderWidth = 84;
constexpr int gap = 8;
constexpr int miniKnob = 26;
constexpr int miniGap = 10;
}

LevelControl::LevelControl (juce::AudioProcessorValueTreeState& state, const juce::String& id, juce::Colour accentColour)
    : parameterId (id),
      parameter (*state.getParameter (id)),
      accent (accentColour),
      fader (accentColour),
      attachment (state, id, fader)
{
    fader.setSliderStyle (juce::Slider::LinearHorizontal);
    fader.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    fader.setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
    fader.setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    fader.setPopupMenuEnabled (false);
    fader.setWantsKeyboardFocus (false);
    fader.setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    fader.onValueChange = [this]
    {
        valueText = parameter.getCurrentValueAsText();
        repaint();
    };
    addAndMakeVisible (fader);
    valueText = parameter.getCurrentValueAsText();
}

void LevelControl::Fader::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto track = bounds.withSizeKeepingCentre (bounds.getWidth(), 4.0f);
    g.setColour (suite::colours::knobTrack);
    g.fillRoundedRectangle (track, 2.0f);
    const float proportion = static_cast<float> (valueToProportionOfLength (getValue()));
    g.setColour (isEnabled() ? accent : suite::colours::muted);
    g.fillRoundedRectangle (track.withWidth (track.getWidth() * proportion), 2.0f);
}

void LevelControl::resized()
{
    fader.setBounds (labelWidth + gap, 0, faderWidth, getHeight());
}

void LevelControl::paint (juce::Graphics& g)
{
    g.setFont (suite::fonts::ui (11.0f));
    g.setColour (suite::colours::muted);
    g.drawText ("Level", 0, 0, labelWidth, getHeight(), juce::Justification::centredLeft);
    g.setFont (suite::fonts::mono (11.0f));
    g.setColour (accent);
    g.drawText (valueText, labelWidth + gap + faderWidth + gap, 0, getWidth() - (labelWidth + gap + faderWidth + gap), getHeight(),
                juce::Justification::centredLeft);
}

EnvelopeGroup::EnvelopeGroup (juce::AudioProcessorValueTreeState& state, const juce::String& groupName,
                              const std::array<const char*, 4>& parameterIds, juce::Colour accent)
    : name (groupName)
{
    static const char* letters[] { "Attack", "Decay", "Sustain", "Release" };
    for (size_t i = 0; i < 4; ++i)
    {
        ids[i] = parameterIds[i];
        auto knob = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox);
        auto& parameter = *state.getParameter (parameterIds[i]);
        knob->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        knob->setMouseDragSensitivity (200);
        knob->setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
        knob->setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
        knob->setPopupMenuEnabled (false);
        knob->setPopupDisplayEnabled (true, true, nullptr);
        knob->setWantsKeyboardFocus (false);
        knob->setTitle (groupName + " " + letters[i]);
        knob->setColour (juce::Slider::rotarySliderFillColourId, accent);
        knob->textFromValueFunction = [&parameter] (double value)
        { return parameter.getText (parameter.convertTo0to1 (static_cast<float> (value)), 0); };
        auto* raw = knob.get();
        knob->onValueChange = [raw, groupName, i] { raw->setTooltip (groupName + " " + letters[i] + ": " + raw->getTextFromValue (raw->getValue())); };
        addAndMakeVisible (*knob);
        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, parameterIds[i], *knob);
        knob->onValueChange();
        knobs[i] = std::move (knob);
    }
}

void EnvelopeGroup::resized()
{
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i]->setBounds (static_cast<int> (i) * (miniKnob + miniGap), 18, miniKnob, miniKnob);
}

void EnvelopeGroup::paint (juce::Graphics& g)
{
    g.setColour (suite::colours::text);
    g.setFont (suite::fonts::ui (12.0f, suite::fonts::Weight::medium));
    g.drawText (name, 0, 0, getWidth(), 20, juce::Justification::centredLeft);

    static const char* letters[] { "A", "D", "S", "R" };
    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::mono (10.5f));
    for (size_t i = 0; i < knobs.size(); ++i)
        g.drawText (letters[i], knobs[i]->getBounds().withY (knobs[i]->getBottom() - 1).withHeight (getHeight() - knobs[i]->getBottom() + 1),
                    juce::Justification::centredTop);
}

ActivityBox::ActivityBox (RumblerAudioProcessor& p) : processor (p)
{
    setInterceptsMouseClicks (false, false);
    setTitle ("Activity");
    refresh();
    startTimerHz (30);
}

void ActivityBox::refresh()
{
    const auto activity = processor.getActivity();
    const auto text = midiNoteName (activity.note);
    const bool newAccent = activity.sounding && activity.accent;
    const bool newSlide = activity.sounding && activity.slide;
    if (text != noteText || activity.sounding != sounding || newAccent != accent || newSlide != slide)
    {
        noteText = text;
        sounding = activity.sounding;
        accent = newAccent;
        slide = newSlide;
        repaint();
    }
}

void ActivityBox::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (suite::colours::background);
    g.fillRoundedRectangle (bounds, suite::sizes::segmentRadius);
    g.setColour (suite::colours::border);
    g.drawRoundedRectangle (bounds, suite::sizes::segmentRadius, 1.0f);

    auto area = getLocalBounds().reduced (12, 0);
    g.setFont (suite::fonts::ui (11.0f));
    g.setColour (suite::colours::muted);
    g.drawText ("Note", area.removeFromLeft (28), juce::Justification::centredLeft);
    area.removeFromLeft (14);
    g.setFont (suite::fonts::mono (13.0f, true));
    g.setColour (sounding ? suite::colours::text : suite::colours::muted);
    g.drawText (noteText, area.removeFromLeft (36), juce::Justification::centredLeft);
    area.removeFromLeft (14);

    const auto light = [&g, &area] (const juce::String& label, bool lit)
    {
        const auto colour = suite::palette::yellow;
        auto slot = area.removeFromLeft (70);
        const auto dot = slot.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
        if (lit)
        {
            g.setColour (colour.withAlpha (0.35f));
            g.fillEllipse (dot.expanded (3.0f));
        }
        g.setColour (lit ? colour : suite::colours::knobTrack);
        g.fillEllipse (dot);
        slot.removeFromLeft (6);
        g.setFont (suite::fonts::ui (11.0f, suite::fonts::Weight::semiBold));
        g.setColour (lit ? colour : suite::colours::muted);
        g.drawText (label, slot, juce::Justification::centredLeft);
    };
    light ("Accent", accent);
    light ("Slide", slide);
}

Note::Note (const juce::String& noteText) : text (noteText)
{
    setInterceptsMouseClicks (false, false);
}

void Note::paint (juce::Graphics& g)
{
    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::ui (11.0f));
    g.drawFittedText (text, getLocalBounds(), juce::Justification::centredLeft, 3, 1.0f);
}

TitleButton::TitleButton (const juce::String& name, const juce::String& tooltip, juce::Colour accentColour)
    : juce::Button (name), accent (accentColour)
{
    setTooltip (tooltip);
    setTitle (name);
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void TitleButton::paintButton (juce::Graphics& g, bool isMouseOverButton, bool isButtonDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    auto fill = suite::colours::segmentFill;
    if (isMouseOverButton || isButtonDown)
        fill = fill.brighter (0.15f);
    g.setColour (fill);
    g.fillRoundedRectangle (bounds, suite::sizes::segmentRadius);
    g.setColour (isMouseOverButton ? accent : suite::colours::border);
    g.drawRoundedRectangle (bounds, suite::sizes::segmentRadius, 1.0f);
    g.setColour (accent);
    const auto centre = bounds.getCentre();
    for (int i = -1; i <= 1; ++i)
        g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (centre.translated (static_cast<float> (i) * 5.0f, 0.0f)));
}

juce::String midiNoteName (int note)
{
    if (note < 0 || note > 127)
        return "-";
    return juce::MidiMessage::getMidiNoteName (note, true, true, 4);
}
}
