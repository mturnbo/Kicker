#include "ui/KickerLookAndFeel.h"

#include "BinaryData.h"

namespace kicker::ui
{
juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Typeface::Ptr wordmarkTypeface()
{
    static const auto typeface = juce::Typeface::createSystemTypefaceFor (BinaryData::RacingSansOneRegular_ttf,
                                                                          BinaryData::RacingSansOneRegular_ttfSize);
    return typeface;
}

juce::Font wordmarkFont()
{
    return juce::Font (juce::FontOptions (wordmarkTypeface()).withHeight (sizes::wordmarkHeight));
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& title)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (bounds, sizes::panelCorner);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (bounds.reduced (0.5f), sizes::panelCorner, 1.0f);

    if (title.isNotEmpty())
    {
        g.setColour (colours::muted);
        g.setFont (font (sizes::panelTitleFont, true).withExtraKerningFactor (0.08f));
        g.drawText (title.toUpperCase(), bounds.reduced (12.0f, 9.0f).withHeight (14.0f), juce::Justification::topLeft);
    }
}

KickerLookAndFeel::KickerLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::background);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::Label::textWhenEditingColourId, colours::text);
    setColour (juce::Label::backgroundWhenEditingColourId, colours::background);
    setColour (juce::Label::outlineWhenEditingColourId, colours::accent);
    setColour (juce::TextEditor::highlightColourId, colours::accent.withAlpha (0.4f));
    setColour (juce::TextEditor::highlightedTextColourId, colours::text);
    setColour (juce::CaretComponent::caretColourId, colours::accent);
    setColour (juce::TextButton::buttonColourId, colours::panel);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::textColourOnId, colours::text);
    setColour (juce::ComboBox::backgroundColourId, colours::panel);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::outlineColourId, colours::panelBorder);
    setColour (juce::ComboBox::arrowColourId, colours::muted);
    setColour (juce::AlertWindow::backgroundColourId, colours::panel);
    setColour (juce::AlertWindow::textColourId, colours::text);
    setColour (juce::AlertWindow::outlineColourId, colours::panelBorder);
    setColour (juce::TextEditor::backgroundColourId, colours::background);
    setColour (juce::TextEditor::textColourId, colours::text);
    setColour (juce::TextEditor::outlineColourId, colours::panelBorder);
    setColour (juce::TextEditor::focusedOutlineColourId, colours::accent);
    setColour (juce::PopupMenu::headerTextColourId, colours::muted);
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

void KickerLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = diameter * 0.5f - 3.0f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const float thickness = 3.5f;

    juce::Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (colours::track);
    g.strokePath (trackArc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (sliderPos > 0.0f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (slider.isEnabled() ? colours::accent : colours::muted);
        g.strokePath (valueArc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float capRadius = radius - 6.0f;
    g.setColour (colours::background);
    g.fillEllipse (centre.x - capRadius, centre.y - capRadius, capRadius * 2.0f, capRadius * 2.0f);

    const auto tip = centre.getPointOnCircumference (capRadius - 2.0f, angle);
    const auto base = centre.getPointOnCircumference (capRadius * 0.35f, angle);
    g.setColour (colours::text);
    g.drawLine ({ base, tip }, 2.0f);
}

void KickerLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                              bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = colours::panel;
    if (isButtonDown)
        fill = colours::accent.withAlpha (0.35f);
    else if (isMouseOverButton)
        fill = colours::panel.brighter (0.15f);

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
}

void KickerLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                      int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
    g.setColour (box.isMouseOver (true) ? colours::panel.brighter (0.15f) : colours::panel);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    // Caret
    const float cx = static_cast<float> (width) - 16.0f;
    const float cy = static_cast<float> (height) * 0.5f;
    juce::Path caret;
    caret.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (colours::muted);
    g.fillPath (caret);
}

juce::Font KickerLookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (13.0f, true); }
juce::Font KickerLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return font (14.0f, true); }
juce::Font KickerLookAndFeel::getPopupMenuFont() { return font (13.0f); }

void KickerLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    // Centre the name, leaving room for the caret on the right.
    label.setBounds (24, 1, box.getWidth() - 48, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centred);
}
}
