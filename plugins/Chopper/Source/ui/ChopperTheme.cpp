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
}
