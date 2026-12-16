namespace suite
{
namespace
{
constexpr int arrowWidth = 30;
constexpr float badgeGap = 10.0f;

juce::Font nameFont() { return fonts::ui (13.0f, fonts::Weight::semiBold); }
juce::Font badgeFont() { return fonts::withTracking (fonts::ui (9.0f, fonts::Weight::semiBold), 0.9f); }
}

PresetPill::ChevronButton::ChevronButton (const juce::String& name, bool left) : juce::Button (name), pointsLeft (left)
{
    setWantsKeyboardFocus (false);
    setTooltip (name);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PresetPill::ChevronButton::paintButton (juce::Graphics& g, bool isMouseOverButton, bool isButtonDown)
{
    const auto centre = getLocalBounds().toFloat().getCentre();
    const float direction = pointsLeft ? -1.0f : 1.0f;
    juce::Path chevron;
    chevron.startNewSubPath (centre.x - 2.5f * direction, centre.y - 5.0f);
    chevron.lineTo (centre.x + 2.5f * direction, centre.y);
    chevron.lineTo (centre.x - 2.5f * direction, centre.y + 5.0f);

    g.setColour (isButtonDown ? colours::text : (isMouseOverButton ? colours::text.withAlpha (0.9f) : colours::muted));
    g.strokePath (chevron, juce::PathStrokeType (1.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

PresetPill::PresetPill()
{
    setWantsKeyboardFocus (false);
    setTitle ("Preset");
    previousButton.onClick = [this] { if (onPrevious) onPrevious(); };
    nextButton.onClick = [this] { if (onNext) onNext(); };
    addAndMakeVisible (previousButton);
    addAndMakeVisible (nextButton);
}

void PresetPill::setPreset (const juce::String& name, bool modified, bool isFactory)
{
    if (name == presetName && modified == isModified && isFactory == factory)
        return;

    presetName = name;
    isModified = modified;
    factory = isFactory;
    setDescription (getDisplayedText());
    repaint();
}

juce::String PresetPill::getDisplayedText() const
{
    return isModified ? presetName + " *" : presetName;
}

juce::Rectangle<int> PresetPill::getNameArea() const
{
    return getLocalBounds().reduced (arrowWidth, 0);
}

void PresetPill::resized()
{
    previousButton.setBounds (getLocalBounds().removeFromLeft (arrowWidth));
    nextButton.setBounds (getLocalBounds().removeFromRight (arrowWidth));
}

void PresetPill::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (nameHovered ? colours::card.brighter (0.08f) : colours::card);
    g.fillRoundedRectangle (bounds, sizes::pillRadius);
    g.setColour (colours::border);
    g.drawRoundedRectangle (bounds, sizes::pillRadius, 1.0f);

    // Name centred in the pill, the badge just after it; the name shrinks to fit if needed.
    const auto area = getNameArea().toFloat().reduced (8.0f, 0.0f);
    const auto badge = getBadgeText();
    const float badgeWidth = textWidth (badgeFont(), badge) + 2.0f;
    const float maxNameWidth = area.getWidth() - 2.0f * (badgeWidth + badgeGap);
    const float nameWidth = juce::jmin (maxNameWidth, textWidth (nameFont(), getDisplayedText()) + 2.0f);
    const auto nameBox = area.withSizeKeepingCentre (nameWidth, area.getHeight());

    g.setColour (colours::text);
    g.setFont (nameFont());
    g.drawFittedText (getDisplayedText(), nameBox.toNearestInt(), juce::Justification::centred, 1, 0.8f);

    g.setColour (colours::muted);
    g.setFont (badgeFont());
    g.drawText (badge, juce::Rectangle<float> (nameBox.getRight() + badgeGap, area.getY(), badgeWidth, area.getHeight()),
                juce::Justification::centredLeft);
}

void PresetPill::mouseDown (const juce::MouseEvent& event)
{
    if (getNameArea().contains (event.getPosition()) && onNameClicked)
        onNameClicked();
}

void PresetPill::mouseMove (const juce::MouseEvent& event)
{
    const bool over = getNameArea().contains (event.getPosition());
    setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (over != nameHovered)
    {
        nameHovered = over;
        repaint();
    }
}

void PresetPill::mouseExit (const juce::MouseEvent&)
{
    nameHovered = false;
    repaint();
}
}
