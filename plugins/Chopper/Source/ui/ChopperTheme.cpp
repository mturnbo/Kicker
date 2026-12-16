#include "ui/ChopperTheme.h"

#include "BinaryData.h"

namespace chopper::ui
{
namespace
{
constexpr float wordmarkHeight = 26.0f;
}

juce::Typeface::Ptr wordmarkTypeface()
{
    static const auto typeface = juce::Typeface::createSystemTypefaceFor (BinaryData::RacingSansOneRegular_ttf,
                                                                          BinaryData::RacingSansOneRegular_ttfSize);
    return typeface;
}

juce::Font wordmarkFont()
{
    return juce::Font (juce::FontOptions (wordmarkTypeface()).withHeight (wordmarkHeight));
}

juce::Colour padColour (int pad)
{
    const juce::Colour colours[] = { suite::palette::teal, suite::palette::violet, suite::palette::yellow,
                                     suite::palette::rose, suite::palette::blue,   suite::palette::orange,
                                     suite::palette::green, suite::palette::pink };
    return colours[static_cast<size_t> (pad) % std::size (colours)];
}
}
