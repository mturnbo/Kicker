#include "ui/Lane.h"

namespace rumbler::ui
{
namespace
{
constexpr int titleTop = 12;
constexpr int titleHeight = 20;
constexpr int titleGap = 8;
}

Lane::Lane (int laneNumber, const juce::String& laneTitle, const juce::String& laneDescription, juce::Colour accentColour)
    : number (laneNumber), title (laneTitle), description (laneDescription), accent (accentColour)
{
    setTitle (laneTitle);
}

void Lane::addControl (juce::Component& control, int column, int row, int span, int height, int rightInset)
{
    placements.push_back ({ &control, column, row, span, height, rightInset });
    addAndMakeVisible (control);
    resized();
}

void Lane::addTitleControl (juce::Component& control, int width)
{
    titleControls.push_back ({ &control, width });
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
    const float columnWidth = static_cast<float> (getWidth() - left - gridRightPadding) / columns;

    for (const auto& p : placements)
    {
        const int x = left + juce::roundToInt (p.column * columnWidth);
        const int right = left + juce::roundToInt ((p.column + p.span) * columnWidth) - p.rightInset;
        const int rowTop = firstRow + p.row * suite::sizes::rowPitch;
        const int y = rowTop + (suite::sizes::knobDiameter - p.height) / 2;
        p.control->setBounds (x, y, right - x, p.height);
    }

    int right = getWidth() - suite::sizes::cardPadding;
    for (const auto& t : titleControls)
    {
        t.control->setBounds (right - t.width, titleTop, t.width, titleHeight);
        right -= t.width + titleGap;
    }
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
