namespace suite
{
namespace
{
constexpr int titleTop = 14;
constexpr int titleHeight = 16;
constexpr int bottomPadding = 26;
constexpr int rowRightPadding = 6; // values run closer to the right edge than the knobs to the left
}

ModuleCard::ModuleCard (int cardNumber, const juce::String& cardTitle, juce::Colour accentColour)
    : number (cardNumber), title (cardTitle), accent (accentColour)
{
    setTitle (cardTitle);
}

void ModuleCard::addRow (juce::Component& row, int rowHeight)
{
    rows.push_back (&row);
    rowHeights.push_back (rowHeight);
    addAndMakeVisible (row);
    resized();
}

int ModuleCard::heightFor (int numRows)
{
    return sizes::cardFirstRow + (numRows - 1) * sizes::rowPitch + sizes::knobDiameter + bottomPadding;
}

void ModuleCard::resized()
{
    for (size_t i = 0; i < rows.size(); ++i)
        rows[i]->setBounds (sizes::cardPadding, sizes::cardFirstRow + static_cast<int> (i) * sizes::rowPitch,
                            getWidth() - sizes::cardPadding - rowRightPadding, rowHeights[i]);
}

void ModuleCard::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawCard (g, bounds);

    // The accent bar follows the card's rounded top corners.
    {
        juce::Graphics::ScopedSaveState state (g);
        juce::Path shape;
        shape.addRoundedRectangle (bounds, sizes::cardRadius);
        g.reduceClipRegion (shape);
        g.setColour (accent);
        g.fillRect (bounds.withHeight (sizes::accentBar));
    }

    auto header = getLocalBounds().reduced (sizes::cardPadding, 0).withY (titleTop).withHeight (titleHeight);
    const auto numberFont = fonts::mono (11.0f);
    const auto numberText = juce::String (number).paddedLeft ('0', 2);
    g.setColour (colours::muted);
    g.setFont (numberFont);
    g.drawText (numberText, header.removeFromLeft (juce::roundToInt (textWidth (numberFont, numberText)) + 1),
                juce::Justification::centredLeft);
    header.removeFromLeft (8);

    g.setColour (accent);
    g.setFont (fonts::withTracking (fonts::ui (11.0f, fonts::Weight::bold), 1.1f));
    g.drawText (title.toUpperCase(), header, juce::Justification::centredLeft);
}
}
