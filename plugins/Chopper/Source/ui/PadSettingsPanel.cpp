#include "ui/PadSettingsPanel.h"

namespace chopper::ui
{
PadCard::PadCard (int number, const juce::String& title, juce::Colour accent, int padIndex)
    : suite::ModuleCard (number, title, accent), pad (padIndex)
{
}

void PadCard::paint (juce::Graphics& g)
{
    suite::ModuleCard::paint (g);
    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::withTracking (suite::fonts::mono (10.0f), 0.5f));
    g.drawText ("PAD " + juce::String (pad + 1), getLocalBounds().reduced (suite::sizes::cardPadding, 0).withY (14).withHeight (16),
                juce::Justification::centredRight, false);
}

PadSettingsPanel::PadSettingsPanel (juce::AudioProcessorValueTreeState& s) : state (s)
{
    showPad (0);
}

PadCard& PadSettingsPanel::addCard (int index, const char* title, juce::Colour accent)
{
    auto& card = cards[static_cast<size_t> (index)];
    card = std::make_unique<PadCard> (index + 1, title, accent, pad);
    addAndMakeVisible (*card);
    return *card;
}

void PadSettingsPanel::addKnob (PadCard& card, const char* parameterName, const char* displayName)
{
    auto knob = std::make_unique<suite::KnobRow> (state, padParameterId (pad, parameterName), displayName, card.getAccent());
    card.addRow (*knob, suite::KnobRow::height);
    controls.emplace_back (parameterName, std::move (knob));
}

void PadSettingsPanel::addSegments (PadCard& card, const char* parameterName, const char* caption)
{
    auto segments = std::make_unique<suite::SegmentedControl> (state, padParameterId (pad, parameterName), caption, card.getAccent());
    card.addRow (*segments, suite::SegmentedControl::height);
    controls.emplace_back (parameterName, std::move (segments));
}

void PadSettingsPanel::showPad (int newPad)
{
    if (newPad == pad)
        return;
    pad = newPad;

    // The cards hold pointers to the controls, so they go first.
    for (auto& card : cards)
        card.reset();
    controls.clear();

    auto& pitch = addCard (0, "Pitch", suite::palette::violet);
    addKnob (pitch, padParam::pitch, "Pitch");
    addKnob (pitch, padParam::fine, "Fine");
    addSegments (pitch, padParam::direction, "Direction");

    auto& play = addCard (1, "Play", suite::palette::yellow);
    addSegments (play, padParam::mode, "Mode");
    addSegments (play, padParam::choke, "Choke group");
    addKnob (play, padParam::velSens, "Vel Sens");

    auto& amp = addCard (2, "Amp", suite::palette::teal);
    addKnob (amp, padParam::volume, "Volume");
    addKnob (amp, padParam::pan, "Pan");
    addKnob (amp, padParam::fadeIn, "Fade in");
    addKnob (amp, padParam::fadeOut, "Fade out");

    auto& filter = addCard (3, "Filter", suite::palette::rose);
    addSegments (filter, padParam::filterType, "Type");
    addKnob (filter, padParam::cutoff, "Cutoff");
    addKnob (filter, padParam::resonance, "Res");

    resized();
}

juce::Component* PadSettingsPanel::findControl (const char* parameterName) const
{
    for (const auto& [name, control] : controls)
        if (name == parameterName)
            return control.get();
    return nullptr;
}

void PadSettingsPanel::resized()
{
    for (size_t i = 0; i < cards.size(); ++i)
        if (cards[i] != nullptr)
            cards[i]->setBounds (static_cast<int> (i) * (cardWidth + cardGap), 0, cardWidth, getHeight());
}
}
