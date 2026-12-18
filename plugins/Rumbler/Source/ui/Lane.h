#pragma once

#include <suite_ui/suite_ui.h>

namespace rumbler::ui
{
// One full-width section of the plain layout: a suite card with a coloured top bar, a number, an uppercase
// title and a short description, holding its controls on a grid of columns and 62 px rows. The controls
// are owned elsewhere; the lane only parents and places them. An optional control sits at the right of the
// title row (the layer's Mute button).
class Lane : public juce::Component
{
public:
    static constexpr int columns = 7;
    static constexpr int firstRow = 44;
    static constexpr int bottomPadding = 14;

    Lane (int number, const juce::String& title, const juce::String& description, juce::Colour accent);

    juce::Colour getAccent() const { return accent; }

    // Places a control at a column (0-based) and row, spanning one or more columns. A taller control such as a
    // SegmentedControl, whose caption sits above its row, is centred on the row's 40 px instead.
    void addControl (juce::Component& control, int column, int row, int span, int height);
    void setTitleControl (juce::Component& control, int width);

    static int heightFor (int numRows);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Placement
    {
        juce::Component* control;
        int column, row, span, height;
    };

    int number;
    juce::String title;
    juce::String description;
    juce::Colour accent;
    std::vector<Placement> placements;
    juce::Component* titleControl = nullptr;
    int titleControlWidth = 0;
};
}
