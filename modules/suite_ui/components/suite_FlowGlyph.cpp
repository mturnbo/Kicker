namespace suite
{
FlowGlyph::FlowGlyph (Kind glyphKind) : kind (glyphKind)
{
    setInterceptsMouseClicks (false, false);
}

void FlowGlyph::paint (juce::Graphics& g)
{
    const auto centre = getLocalBounds().toFloat().getCentre();
    const juce::PathStrokeType stroke (2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded);
    juce::Path path;

    if (kind == Kind::chevron)
    {
        path.startNewSubPath (centre.x - 2.5f, centre.y - 5.0f);
        path.lineTo (centre.x + 2.5f, centre.y);
        path.lineTo (centre.x - 2.5f, centre.y + 5.0f);
    }
    else
    {
        path.startNewSubPath (centre.x - 5.0f, centre.y);
        path.lineTo (centre.x + 5.0f, centre.y);
        path.startNewSubPath (centre.x, centre.y - 5.0f);
        path.lineTo (centre.x, centre.y + 5.0f);
    }

    g.setColour (colours::muted);
    g.strokePath (path, stroke);
}
}
