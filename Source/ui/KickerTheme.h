#pragma once

#include <suite_ui/suite_ui.h>

namespace kicker::ui
{
// Kicker's module colours, from the suite palette. The displays use the same colours as the cards.
namespace moduleColours
{
inline const juce::Colour pitch = suite::palette::violet;
inline const juce::Colour body = suite::palette::teal;
inline const juce::Colour ampEnv = suite::palette::orange;
inline const juce::Colour click = suite::palette::yellow;
inline const juce::Colour drive = suite::palette::rose;
inline const juce::Colour output = suite::palette::blue;
}

// Racing Sans One (SIL OFL 1.1, embedded from Resources/Fonts), used only for the KICKER wordmark.
juce::Typeface::Ptr wordmarkTypeface();
juce::Font wordmarkFont();
}
