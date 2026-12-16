namespace suite
{
namespace
{
constexpr double flashMs = 150.0;
constexpr float buttonDiameter = 30.0f;
constexpr float stripeHeight = 2.0f;
}

PlayBar::PlayBar (const juce::String& titleText, const juce::String& hintText) : title (titleText), hint (hintText)
{
    setWantsKeyboardFocus (false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setTitle (title);
    setDescription (hint);
}

void PlayBar::setStripeColours (std::vector<juce::Colour> colours)
{
    stripe = std::move (colours);
    repaint();
}

void PlayBar::setDotColour (juce::Colour colour)
{
    dot = colour;
    repaint();
}

bool PlayBar::isPlayLit() const
{
    return playLitUntil > juce::Time::getMillisecondCounterHiRes();
}

bool PlayBar::isMidiLit() const
{
    return midiLitUntil > juce::Time::getMillisecondCounterHiRes();
}

void PlayBar::flashPlay()
{
    playLitUntil = juce::Time::getMillisecondCounterHiRes() + flashMs;
    repaint();
    startTimer (static_cast<int> (flashMs) + 10);
}

void PlayBar::flashMidi()
{
    midiLitUntil = juce::Time::getMillisecondCounterHiRes() + flashMs;
    repaint();
    startTimer (static_cast<int> (flashMs) + 10);
}

void PlayBar::timerCallback()
{
    stopTimer();
    repaint();
}

void PlayBar::mouseDown (const juce::MouseEvent&)
{
    pressed = true;
    if (onPlay)
        onPlay();
    flashPlay();
}

void PlayBar::mouseUp (const juce::MouseEvent&)
{
    pressed = false;
    repaint();
}

void PlayBar::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawCard (g, bounds);

    // Stripe along the top edge, one equal stretch per module colour, inset to clear the rounded corners.
    if (! stripe.empty())
    {
        const auto line = bounds.reduced (sizes::cardRadius, 0.0f).withHeight (stripeHeight);
        const float step = line.getWidth() / static_cast<float> (stripe.size());
        for (size_t i = 0; i < stripe.size(); ++i)
        {
            g.setColour (stripe[i]);
            g.fillRect (line.withX (line.getX() + step * static_cast<float> (i)).withWidth (step));
        }
    }

    // Play button
    const auto button = juce::Rectangle<float> (buttonDiameter, buttonDiameter)
                            .withCentre ({ bounds.getX() + 12.0f + buttonDiameter * 0.5f, bounds.getCentreY() });
    if (isPlayLit())
    {
        g.setColour (colours::text.withAlpha (0.25f));
        g.fillEllipse (button.expanded (4.0f));
    }
    g.setColour (pressed ? colours::text.darker (0.25f) : colours::text);
    g.fillEllipse (button);
    juce::Path triangle;
    const auto c = button.getCentre();
    triangle.addTriangle (c.x - 4.0f, c.y - 6.0f, c.x - 4.0f, c.y + 6.0f, c.x + 6.5f, c.y);
    g.setColour (colours::background);
    g.fillPath (triangle);

    // Title and hint
    const float textX = button.getRight() + 12.0f;
    const float textRight = bounds.getRight() - 110.0f;
    g.setColour (colours::text);
    g.setFont (fonts::ui (14.0f, fonts::Weight::semiBold));
    g.drawText (title, juce::Rectangle<float> (textX, bounds.getCentreY() - 17.0f, textRight - textX, 18.0f),
                juce::Justification::centredLeft);
    g.setColour (colours::muted);
    g.setFont (fonts::ui (12.0f));
    g.drawText (hint, juce::Rectangle<float> (textX, bounds.getCentreY() + 1.0f, textRight - textX, 16.0f),
                juce::Justification::centredLeft);

    // MIDI-in dot
    const auto label = juce::String ("MIDI in");
    const auto labelFont = fonts::ui (12.0f);
    const float labelWidth = textWidth (labelFont, label) + 2.0f;
    const auto labelArea = juce::Rectangle<float> (bounds.getRight() - 24.0f - labelWidth, bounds.getY(), labelWidth, bounds.getHeight());
    const auto dotArea = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ labelArea.getX() - 10.0f, bounds.getCentreY() });
    const bool lit = isMidiLit();
    if (lit)
    {
        g.setColour (dot.withAlpha (0.3f));
        g.fillEllipse (dotArea.expanded (4.0f));
    }
    g.setColour (lit ? dot : dot.withAlpha (0.3f));
    g.fillEllipse (dotArea);
    g.setColour (colours::muted);
    g.setFont (labelFont);
    g.drawText (label, labelArea, juce::Justification::centredLeft);
}
}
