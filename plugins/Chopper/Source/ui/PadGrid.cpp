#include "ui/PadGrid.h"
#include "ui/ChopperTheme.h"

namespace chopper::ui
{
namespace
{
constexpr int padding = 12;
constexpr int gridTop = 40;
constexpr int columnGap = 8;
constexpr int rowGap = 10;
constexpr int columns = 4;
constexpr float padRadius = 6.0f;
constexpr int inset = 8; // inside a pad
}

PadGrid::PadGrid()
{
    setTitle ("Pads");
}

void PadGrid::setPads (const std::array<PadInfo, numPads>& newPads)
{
    bool changed = false;
    for (size_t pad = 0; pad < pads.size(); ++pad)
    {
        const auto& a = pads[pad];
        const auto& b = newPads[pad];
        changed = changed || ! juce::exactlyEqual (a.slice.start, b.slice.start) || ! juce::exactlyEqual (a.slice.end, b.slice.end)
               || a.reverse != b.reverse || a.gate != b.gate;
    }
    if (! changed)
        return;
    pads = newPads;
    repaint();
}

void PadGrid::setSelectedPad (int pad)
{
    if (pad == selected)
        return;
    selected = pad;
    repaint();
}

void PadGrid::setLit (int pad, bool isLitNow)
{
    auto& flag = lit[static_cast<size_t> (pad)];
    if (flag == isLitNow)
        return;
    flag = isLitNow;
    repaint (getPadBounds (pad).expanded (2));
}

juce::Rectangle<int> PadGrid::getPadBounds (int pad) const
{
    // Drum Rack order: pad 1 bottom left, rows going up.
    const int column = pad % columns;
    const int row = (columns - 1) - pad / columns;
    return { padding + column * (padWidth + columnGap), gridTop + row * (padHeight + rowGap), padWidth, padHeight };
}

int PadGrid::padAt (juce::Point<int> point) const
{
    for (int pad = 0; pad < numPads; ++pad)
        if (getPadBounds (pad).contains (point))
            return pad;
    return -1;
}

void PadGrid::mouseDown (const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu())
    {
        const int pad = padAt (event.getPosition());
        if (pad < 0)
            return;
        if (onPadSelected)
            onPadSelected (pad);
        juce::PopupMenu menu;
        menu.addItem ("Clear slice", ! pads[static_cast<size_t> (pad)].slice.isEmpty(), false, [this, pad]
        {
            if (onClearSlice)
                onClearSlice (pad);
        });
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        return;
    }

    pressed = padAt (event.getPosition());
    if (pressed >= 0 && onPadDown)
        onPadDown (pressed);
}

void PadGrid::mouseUp (const juce::MouseEvent&)
{
    if (pressed >= 0 && onPadUp)
        onPadUp (pressed);
    pressed = -1;
}

void PadGrid::paint (juce::Graphics& g)
{
    suite::drawCard (g, getLocalBounds().toFloat());

    auto header = juce::Rectangle<int> (padding, 12, getWidth() - 2 * padding, 16);
    const auto titleFont = suite::fonts::withTracking (suite::fonts::ui (11.0f, suite::fonts::Weight::bold), 1.1f);
    g.setColour (suite::colours::text);
    g.setFont (titleFont);
    g.drawText ("PADS", header.removeFromLeft (juce::roundToInt (suite::textWidth (titleFont, "PADS")) + 2), juce::Justification::centredLeft);
    header.removeFromLeft (8);
    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::mono (11.0f));
    g.drawText (juce::String::fromUTF8 ("C1 \xe2\x80\x93 D#2 \xc2\xb7 Drum Rack layout"), header, juce::Justification::centredLeft);

    for (int pad = 0; pad < numPads; ++pad)
        paintPad (g, pad);
}

void PadGrid::paintPad (juce::Graphics& g, int pad) const
{
    const auto& info = pads[static_cast<size_t> (pad)];
    const auto bounds = getPadBounds (pad).toFloat();
    const auto colour = padColour (pad);
    const bool empty = info.slice.isEmpty();
    const bool isSelected = pad == selected;
    const bool isLitNow = lit[static_cast<size_t> (pad)];

    g.setColour (suite::colours::segmentFill);
    g.fillRoundedRectangle (bounds, padRadius);
    if (isSelected || isLitNow)
    {
        g.setColour (colour.withAlpha (isLitNow ? 0.38f : 0.16f));
        g.fillRoundedRectangle (bounds, padRadius);
    }
    g.setColour (isSelected ? colour : suite::colours::border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), padRadius, isSelected ? 1.5f : 1.0f);

    const float dim = empty ? 0.55f : 1.0f;
    auto area = bounds.reduced (static_cast<float> (inset), 6.0f);

    // Top row: number, and the badges on the right.
    auto top = area.removeFromTop (14.0f);
    g.setColour ((empty ? suite::colours::muted : colour).withMultipliedAlpha (dim));
    g.setFont (suite::fonts::mono (11.0f, true));
    g.drawText (juce::String (pad + 1).paddedLeft ('0', 2), top, juce::Justification::centredLeft, false);

    const auto badge = [&] (const char* letter)
    {
        const auto box = top.removeFromRight (14.0f);
        top.removeFromRight (3.0f);
        g.setColour (colour.withAlpha (0.16f));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (colour);
        g.drawRoundedRectangle (box.reduced (0.5f), 3.0f, 1.0f);
        g.setFont (suite::fonts::mono (9.0f, true));
        g.drawText (letter, box, juce::Justification::centred, false);
    };
    if (! empty && info.reverse)
        badge ("R");
    if (! empty && info.gate)
        badge ("G");

    // Middle: the slice's colour bar, or "empty".
    auto middle = area.removeFromTop (20.0f);
    if (empty)
    {
        g.setColour (suite::colours::muted.withMultipliedAlpha (dim));
        g.setFont (suite::fonts::ui (11.0f));
        g.drawText ("empty", middle, juce::Justification::centredLeft, false);
    }
    else
    {
        g.setColour (colour.withAlpha (0.85f));
        g.fillRoundedRectangle (middle.withSizeKeepingCentre (middle.getWidth(), 3.0f), 1.5f);
    }

    // Bottom: note and slice length.
    g.setFont (suite::fonts::mono (10.0f));
    g.setColour (suite::colours::muted.withMultipliedAlpha (dim));
    g.drawText (noteNameForPad (pad), area, juce::Justification::bottomLeft, false);
    if (! empty)
    {
        g.setColour (isSelected ? colour : suite::colours::muted);
        g.drawText (juce::String (info.slice.length(), 2) + "s", area, juce::Justification::bottomRight, false);
    }
}
}
