#pragma once

#include <suite_ui/suite_ui.h>

#include "Pads.h"

namespace chopper::ui
{
// The PADS card: 16 pads in a 4x4 grid laid out like a Drum Rack, pad 1 at the bottom left and pad 16 at the top
// right. Each pad shows its number, note, slice length and colour, with R and G badges when it plays reversed
// or in gate mode. Pads with no slice are dimmed. Pressing a pad selects it and plays it until release;
// right-clicking selects it and offers Clear slice.
class PadGrid : public juce::Component
{
public:
    struct PadInfo
    {
        Slice slice;
        bool reverse = false;
        bool gate = false;
    };

    PadGrid();

    void setPads (const std::array<PadInfo, numPads>&);
    void setSelectedPad (int);
    void setLit (int pad, bool); // flashes while a hit arrives
    int getSelectedPad() const { return selected; }
    bool isLit (int pad) const { return lit[static_cast<size_t> (pad)]; }
    const PadInfo& getPad (int pad) const { return pads[static_cast<size_t> (pad)]; }

    juce::Rectangle<int> getPadBounds (int pad) const;
    int padAt (juce::Point<int>) const; // -1 between pads

    std::function<void (int pad)> onPadDown;
    std::function<void (int pad)> onPadUp;
    std::function<void (int pad)> onPadSelected; // right-click: select without playing
    std::function<void (int pad)> onClearSlice;

    static constexpr int padWidth = 74;
    static constexpr int padHeight = 60;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void paintPad (juce::Graphics&, int pad) const;

    std::array<PadInfo, numPads> pads;
    std::array<bool, numPads> lit {};
    int selected = 0;
    int pressed = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PadGrid)
};
}
