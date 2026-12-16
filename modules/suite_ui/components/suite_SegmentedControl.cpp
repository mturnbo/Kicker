namespace suite
{
namespace
{
constexpr int captionHeight = 20;
constexpr int segmentTop = 28;
constexpr int segmentHeight = 24;
constexpr int segmentGap = 2;

juce::AudioParameterChoice& choiceParameter (juce::AudioProcessorValueTreeState& state, const juce::String& id)
{
    auto* choice = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (id));
    jassert (choice != nullptr); // SegmentedControl needs a choice parameter
    return *choice;
}
}

SegmentedControl::Segment::Segment (const juce::String& name, juce::Colour accentColour)
    : juce::Button (name), accent (accentColour)
{
    // Keys stay with the host (e.g. Live's computer MIDI keyboard); screen readers can still reach and press it.
    setWantsKeyboardFocus (false);
    setToggleable (true);
    setClickingTogglesState (false);
    setRadioGroupId (1);
    setTitle (name);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SegmentedControl::Segment::paintButton (juce::Graphics& g, bool isMouseOverButton, bool)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const bool active = getToggleState();
    auto fill = active ? accent.withAlpha (0.18f) : colours::segmentFill;
    if (! active && isMouseOverButton)
        fill = fill.brighter (0.15f);

    g.setColour (fill);
    g.fillRoundedRectangle (bounds, sizes::segmentRadius);
    g.setColour (active ? accent : colours::border);
    g.drawRoundedRectangle (bounds, sizes::segmentRadius, 1.0f);
    g.setColour (active ? accent : colours::muted);
    g.setFont (fonts::ui (11.0f, fonts::Weight::semiBold));
    g.drawText (getButtonText(), bounds, juce::Justification::centred);
}

SegmentedControl::SegmentedControl (juce::AudioProcessorValueTreeState& state, const juce::String& id,
                                    const juce::String& captionText, juce::Colour accentColour)
    : parameterId (id),
      parameter (choiceParameter (state, id)),
      choices (parameter.choices),
      caption (captionText),
      accent (accentColour),
      attachment (parameter,
                  [this] (float value)
                  {
                      selected = juce::jlimit (0, choices.size() - 1, juce::roundToInt (value));
                      showSelection();
                  },
                  state.undoManager)
{
    setWantsKeyboardFocus (false);
    setTitle (caption);

    for (int i = 0; i < choices.size(); ++i)
    {
        auto& segment = *segments.emplace_back (std::make_unique<Segment> (choices[i], accent));
        // A click, or a screen reader's press or toggle, selects this choice; then every segment shows the result.
        segment.onClick = [this, i]
        {
            selectSegment (i);
            showSelection();
        };
        addAndMakeVisible (segment);
    }

    attachment.sendInitialUpdate();
}

std::unique_ptr<juce::AccessibilityHandler> SegmentedControl::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::group);
}

void SegmentedControl::showSelection()
{
    for (size_t i = 0; i < segments.size(); ++i)
        segments[i]->setToggleState (static_cast<int> (i) == selected, juce::dontSendNotification);
}

juce::Rectangle<int> SegmentedControl::getSegmentBounds (int index) const
{
    const int count = juce::jmax (1, choices.size());
    const int width = (getWidth() - segmentGap * (count - 1)) / count;
    return { index * (width + segmentGap), segmentTop, width, segmentHeight };
}

void SegmentedControl::resized()
{
    for (size_t i = 0; i < segments.size(); ++i)
        segments[i]->setBounds (getSegmentBounds (static_cast<int> (i)));
}

void SegmentedControl::selectSegment (int index)
{
    if (juce::isPositiveAndBelow (index, choices.size()) && index != selected)
        attachment.setValueAsCompleteGesture (static_cast<float> (index));
}

void SegmentedControl::paint (juce::Graphics& g)
{
    g.setColour (colours::text);
    g.setFont (fonts::ui (12.0f, fonts::Weight::medium));
    g.drawText (caption, getLocalBounds().removeFromTop (captionHeight), juce::Justification::centredLeft);
}
}
