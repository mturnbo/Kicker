#pragma once

#include <suite_ui/suite_ui.h>

namespace rumbler::ui
{
// One layer card of the main screen: a suite card with a coloured top bar, a number, an uppercase title and a
// short description, holding its controls on a grid of six columns and 62 px rows. The controls are owned
// elsewhere; the lane only parents and places them. Controls added to the title row line up from its right edge
// (the layer's Level and Mute).
class Lane : public juce::Component
{
public:
    static constexpr int columns = 6;
    static constexpr int firstRow = suite::sizes::cardFirstRow;
    static constexpr int bottomPadding = 26;
    static constexpr int gridRightPadding = 6;
    static constexpr int cellInset = 12; // between a wide control and the next column

    Lane (int number, const juce::String& title, const juce::String& description, juce::Colour accent);

    juce::Colour getAccent() const { return accent; }

    // Places a control at a column (0-based) and row, spanning one or more columns, and inset from the next
    // column by rightInset. A taller control such as a SegmentedControl, whose caption sits above its row, is
    // centred on the row's 40 px instead.
    void addControl (juce::Component& control, int column, int row, int span, int height, int rightInset = cellInset);
    // Adds a control to the title row, to the left of those added before.
    void addTitleControl (juce::Component& control, int width);

    static int heightFor (int numRows);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Placement
    {
        juce::Component* control;
        int column, row, span, height, rightInset;
    };
    struct TitlePlacement
    {
        juce::Component* control;
        int width;
    };

    int number;
    juce::String title;
    juce::String description;
    juce::Colour accent;
    std::vector<Placement> placements;
    std::vector<TitlePlacement> titleControls;
};
}
