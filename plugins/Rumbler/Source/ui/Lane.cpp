#include "ui/Lane.h"

namespace rumbler::ui
{
namespace
{
constexpr int titleTop = 12;
constexpr int titleHeight = 20;
}

Lane::Lane (int laneNumber, const juce::String& laneTitle, const juce::String& laneDescription, juce::Colour accentColour)
    : number (laneNumber), title (laneTitle), description (laneDescription), accent (accentColour)
{
    setTitle (laneTitle);
}

void Lane::addControl (juce::Component& control, int column, int row, int span, int height)
{
    placements.push_back ({ &control, column, row, span, height });
    addAndMakeVisible (control);
    resized();
}

void Lane::setTitleControl (juce::Component& control, int width)
{
    titleControl = &control;
    titleControlWidth = width;
    addAndMakeVisible (control);
    resized();
}

int Lane::heightFor (int numRows)
{
    return firstRow + (numRows - 1) * suite::sizes::rowPitch + suite::sizes::knobDiameter + bottomPadding;
}

void Lane::resized()
{
    const int left = suite::sizes::cardPadding;
    const float columnWidth = static_cast<float> (getWidth() - 2 * left) / columns;

    for (const auto& p : placements)
    {
        const int x = left + juce::roundToInt (p.column * columnWidth);
        const int right = left + juce::roundToInt ((p.column + p.span) * columnWidth) - suite::sizes::cardPadding;
        const int rowTop = firstRow + p.row * suite::sizes::rowPitch;
        const int y = rowTop + (suite::sizes::knobDiameter - p.height) / 2;
        p.control->setBounds (x, y, right - x, p.height);
    }

    if (titleControl != nullptr)
        titleControl->setBounds (getWidth() - suite::sizes::cardPadding - titleControlWidth, titleTop, titleControlWidth, titleHeight);
}

void Lane::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    suite::drawCard (g, bounds);

    {
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path shape;
        shape.addRoundedRectangle (bounds, suite::sizes::cardRadius);
        g.reduceClipRegion (shape);
        g.setColour (accent);
        g.fillRect (bounds.withHeight (suite::sizes::accentBar));
    }

    auto header = getLocalBounds().reduced (suite::sizes::cardPadding, 0).withY (titleTop).withHeight (titleHeight);

    const auto numberFont = suite::fonts::mono (11.0f);
    const auto numberText = juce::String (number).paddedLeft ('0', 2);
    g.setColour (suite::colours::muted);
    g.setFont (numberFont);
    g.drawText (numberText, header.removeFromLeft (juce::roundToInt (suite::textWidth (numberFont, numberText)) + 1),
                juce::Justification::centredLeft);
    header.removeFromLeft (8);

    const auto titleFont = suite::fonts::withTracking (suite::fonts::ui (11.0f, suite::fonts::Weight::bold), 1.1f);
    const auto titleText = title.toUpperCase();
    g.setColour (accent);
    g.setFont (titleFont);
    g.drawText (titleText, header.removeFromLeft (juce::roundToInt (suite::textWidth (titleFont, titleText)) + 2),
                juce::Justification::centredLeft);
    header.removeFromLeft (8);

    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::ui (11.0f));
    g.drawText (description, header, juce::Justification::centredLeft);
}
}
