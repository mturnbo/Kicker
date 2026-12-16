namespace suite
{
namespace
{
constexpr float tooltipFontHeight = 12.0f;
}

SuiteLookAndFeel::SuiteLookAndFeel()
{
    setDefaultSansSerifTypeface (fonts::uiTypeface (fonts::Weight::regular));

    const auto accent = palette::blue;
    setColourScheme ({ colours::background, colours::card, colours::card, colours::muted, colours::text,
                       colours::segmentFill, juce::Colours::white, accent, colours::text });

    setColour (juce::ResizableWindow::backgroundColourId, colours::background);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::Label::textWhenEditingColourId, colours::text);
    setColour (juce::Label::backgroundWhenEditingColourId, colours::background);
    setColour (juce::Label::outlineWhenEditingColourId, accent);
    setColour (juce::TextEditor::backgroundColourId, colours::background);
    setColour (juce::TextEditor::textColourId, colours::text);
    setColour (juce::TextEditor::outlineColourId, colours::border);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, colours::text);
    setColour (juce::CaretComponent::caretColourId, colours::text);
    setColour (juce::TextButton::buttonColourId, colours::segmentFill);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::textColourOnId, colours::text);
    setColour (juce::PopupMenu::backgroundColourId, colours::card);
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::headerTextColourId, colours::muted);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::segmentFill.brighter (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, colours::text);
    setColour (juce::AlertWindow::backgroundColourId, colours::card);
    setColour (juce::AlertWindow::textColourId, colours::text);
    setColour (juce::AlertWindow::outlineColourId, colours::border);
    setColour (juce::ScrollBar::thumbColourId, colours::muted.withAlpha (0.5f));
    setColour (juce::TooltipWindow::backgroundColourId, colours::card);
    setColour (juce::TooltipWindow::textColourId, colours::text);
    setColour (juce::TooltipWindow::outlineColourId, colours::border);
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, colours::knobTrack);
}

void SuiteLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float thickness = 3.0f;
    const float radius = diameter * 0.5f - thickness * 0.5f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    const auto accent = slider.isEnabled() ? slider.findColour (juce::Slider::rotarySliderFillColourId) : colours::muted;
    const juce::PathStrokeType stroke (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (slider.findColour (juce::Slider::rotarySliderOutlineColourId));
    g.strokePath (track, stroke);

    if (sliderPos > 0.0f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (accent);
        g.strokePath (value, stroke);
    }

    // Face and pointer
    const float faceRadius = radius - 5.0f;
    g.setColour (colours::background.interpolatedWith (colours::card, 0.5f));
    g.fillEllipse (juce::Rectangle<float> (faceRadius * 2.0f, faceRadius * 2.0f).withCentre (centre));
    g.setColour (colours::knobTrack);
    g.drawEllipse (juce::Rectangle<float> (faceRadius * 2.0f, faceRadius * 2.0f).withCentre (centre), 1.0f);

    const auto tip = centre.getPointOnCircumference (faceRadius - 3.0f, angle);
    const auto base = centre.getPointOnCircumference (faceRadius * 0.3f, angle);
    g.setColour (colours::text);
    g.drawLine ({ base, tip }, 2.0f);
}

void SuiteLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                             bool isMouseOverButton, bool isButtonDown)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto fill = colours::segmentFill;
    if (isButtonDown)
        fill = fill.brighter (0.4f);
    else if (isMouseOverButton)
        fill = fill.brighter (0.2f);

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, sizes::segmentRadius);
    g.setColour (colours::border);
    g.drawRoundedRectangle (bounds, sizes::segmentRadius, 1.0f);
}

juce::Font SuiteLookAndFeel::getTextButtonFont (juce::TextButton&, int) { return fonts::ui (13.0f, fonts::Weight::semiBold); }
juce::Font SuiteLookAndFeel::getPopupMenuFont() { return fonts::ui (13.0f, fonts::Weight::medium); }

void SuiteLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (colours::card);
    g.setColour (colours::border);
    g.drawRect (0, 0, width, height, 1);
}

void SuiteLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    g.setColour (colours::muted);
    g.setFont (fonts::withTracking (fonts::ui (10.0f, fonts::Weight::bold), 1.0f));
    g.drawText (name.toUpperCase(), area.reduced (12, 0).withTrimmedTop (4), juce::Justification::centredLeft, true);
}

juce::Font SuiteLookAndFeel::getAlertWindowTitleFont() { return fonts::ui (15.0f, fonts::Weight::semiBold); }
juce::Font SuiteLookAndFeel::getAlertWindowMessageFont() { return fonts::ui (13.0f); }
juce::Font SuiteLookAndFeel::getAlertWindowFont() { return fonts::ui (13.0f); }

void SuiteLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    g.setColour (editor.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (juce::Rectangle<int> (width, height).toFloat(), 4.0f);
}

void SuiteLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int width, int height, juce::TextEditor& editor)
{
    if (! editor.isEnabled())
        return;

    const bool focused = editor.hasKeyboardFocus (true) && ! editor.isReadOnly();
    g.setColour (editor.findColour (focused ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId));
    g.drawRoundedRectangle (juce::Rectangle<int> (width, height).toFloat().reduced (0.5f), 4.0f, 1.0f);
}

void SuiteLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar& bar, int x, int y, int width, int height,
                                      bool isScrollbarVertical, int thumbStartPosition, int thumbSize, bool isMouseOver, bool)
{
    if (thumbSize <= 0)
        return;

    const auto thumb = isScrollbarVertical ? juce::Rectangle<int> (x, thumbStartPosition, width, thumbSize)
                                           : juce::Rectangle<int> (thumbStartPosition, y, thumbSize, height);
    const auto colour = bar.findColour (juce::ScrollBar::thumbColourId);
    g.setColour (isMouseOver ? colour.brighter (0.3f) : colour);
    const auto shape = thumb.toFloat().reduced (2.0f);
    g.fillRoundedRectangle (shape, juce::jmin (shape.getWidth(), shape.getHeight()) * 0.5f);
}

juce::Rectangle<int> SuiteLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                         juce::Rectangle<int> parentArea)
{
    const int width = juce::roundToInt (textWidth (fonts::ui (tooltipFontHeight), tipText)) + 18;
    const int height = 24;
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (width + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (height + 6) : screenPos.y + 6,
                                 width, height)
        .constrainedWithin (parentArea);
}

void SuiteLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto bounds = juce::Rectangle<int> (width, height).toFloat();
    g.setColour (colours::card);
    g.fillRoundedRectangle (bounds, sizes::segmentRadius);
    g.setColour (colours::border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), sizes::segmentRadius, 1.0f);
    g.setColour (colours::text);
    g.setFont (fonts::ui (tooltipFontHeight));
    g.drawText (text, bounds.reduced (9.0f, 0.0f), juce::Justification::centredLeft, true);
}
}
