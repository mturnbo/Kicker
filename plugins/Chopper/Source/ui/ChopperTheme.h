#pragma once

#include <suite_ui/suite_ui.h>

namespace chopper::ui
{
// Racing Sans One (SIL OFL 1.1, embedded from Resources/Fonts), used only for the CHOPPER wordmark.
juce::Typeface::Ptr wordmarkTypeface();
juce::Font wordmarkFont();

// Each pad's colour, on the grid and its slice: the suite's eight module colours in turn, so pads 1 and 9 match.
juce::Colour padColour (int pad);
}
