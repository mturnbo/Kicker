#pragma once

namespace suite
{
// One stage of a signal flow: a card with a coloured top bar, a two-digit number and an uppercase title,
// holding its controls in rows 62 px apart. The rows are owned elsewhere; the card only parents and places them.
class ModuleCard : public juce::Component
{
public:
    ModuleCard (int number, const juce::String& title, juce::Colour accent);

    juce::Colour getAccent() const { return accent; }
    const juce::String& getCardTitle() const { return title; }

    // Adds a row below the previous ones. Rows keep their own height, starting on the 62 px grid.
    void addRow (juce::Component& row, int rowHeight);
    const std::vector<juce::Component*>& getRows() const { return rows; }

    // The height a card needs for the given number of rows.
    static int heightFor (int numRows);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    int number;
    juce::String title;
    juce::Colour accent;
    std::vector<juce::Component*> rows;
    std::vector<int> rowHeights;
};
}
