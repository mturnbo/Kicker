namespace suite
{
Header::Header (const juce::String& wordmarkText, juce::Font font, const juce::String& versionText)
    : wordmark (wordmarkText), wordmarkFont (std::move (font)), version (versionText)
{
    setInterceptsMouseClicks (false, true);
    addAndMakeVisible (pill);
}

void Header::resized()
{
    pill.setBounds (getLocalBounds().withSizeKeepingCentre (pillWidth, sizes::pillHeight));
}

void Header::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds();
    g.setColour (colours::text);
    g.setFont (wordmarkFont);
    g.drawText (wordmark, bounds.withRight (pill.getX() - 8), juce::Justification::centredLeft);

    g.setColour (colours::muted);
    g.setFont (fonts::mono (11.0f));
    g.drawText (version, bounds.withLeft (pill.getRight() + 8), juce::Justification::centredRight);
}
}
