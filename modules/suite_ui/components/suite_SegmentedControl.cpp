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
                      repaint();
                  },
                  state.undoManager)
{
    setWantsKeyboardFocus (false);
    setTitle (caption);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    attachment.sendInitialUpdate();
}

juce::Rectangle<int> SegmentedControl::getSegmentBounds (int index) const
{
    const int count = juce::jmax (1, choices.size());
    const int width = (getWidth() - segmentGap * (count - 1)) / count;
    return { index * (width + segmentGap), segmentTop, width, segmentHeight };
}

void SegmentedControl::selectSegment (int index)
{
    if (juce::isPositiveAndBelow (index, choices.size()) && index != selected)
        attachment.setValueAsCompleteGesture (static_cast<float> (index));
}

void SegmentedControl::mouseDown (const juce::MouseEvent& event)
{
    for (int i = 0; i < choices.size(); ++i)
        if (getSegmentBounds (i).contains (event.getPosition()))
            selectSegment (i);
}

void SegmentedControl::paint (juce::Graphics& g)
{
    g.setColour (colours::text);
    g.setFont (fonts::ui (12.0f, fonts::Weight::medium));
    g.drawText (caption, getLocalBounds().removeFromTop (captionHeight), juce::Justification::centredLeft);

    g.setFont (fonts::ui (11.0f, fonts::Weight::semiBold));
    for (int i = 0; i < choices.size(); ++i)
    {
        const auto segment = getSegmentBounds (i).toFloat().reduced (0.5f);
        const bool active = i == selected;
        g.setColour (active ? accent.withAlpha (0.18f) : colours::segmentFill);
        g.fillRoundedRectangle (segment, sizes::segmentRadius);
        g.setColour (active ? accent : colours::border);
        g.drawRoundedRectangle (segment, sizes::segmentRadius, 1.0f);
        g.setColour (active ? accent : colours::muted);
        g.drawText (choices[i], segment, juce::Justification::centred);
    }
}
}
