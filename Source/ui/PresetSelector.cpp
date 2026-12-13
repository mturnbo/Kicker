#include "ui/PresetSelector.h"

#include "ui/KickerLookAndFeel.h"

namespace kicker::ui
{
PresetSelector::PresetSelector()
{
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTitle ("Preset");
}

void PresetSelector::setPresetName (const juce::String& name, bool modified)
{
    if (name == presetName && modified == isModified)
        return;

    presetName = name;
    isModified = modified;
    setDescription (getDisplayedText());
    repaint();
}

juce::String PresetSelector::getDisplayedText() const
{
    return isModified ? presetName + " *" : presetName;
}

void PresetSelector::paint (juce::Graphics& g)
{
    // Same look as the combo box it replaces.
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (isMouseOver (true) ? colours::panel.brighter (0.15f) : colours::panel);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    const float cx = static_cast<float> (getWidth()) - 16.0f;
    const float cy = static_cast<float> (getHeight()) * 0.5f;
    juce::Path caret;
    caret.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (colours::muted);
    g.fillPath (caret);

    g.setColour (colours::text);
    g.setFont (font (13.0f, true));
    g.drawFittedText (getDisplayedText(), getLocalBounds().reduced (24, 1), juce::Justification::centred, 1);
}

void PresetSelector::mouseEnter (const juce::MouseEvent&) { repaint(); }
void PresetSelector::mouseExit (const juce::MouseEvent&) { repaint(); }

void PresetSelector::mouseDown (const juce::MouseEvent&)
{
    if (onClick)
        onClick();
}
}
