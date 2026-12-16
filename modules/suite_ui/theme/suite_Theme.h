#pragma once

namespace suite
{
// Every colour and size of the shared look lives here. Plug-ins pick their module colours from the palette.
namespace colours
{
inline const juce::Colour background { 0xff0b0c10 };
inline const juce::Colour card { 0xff14161c };
inline const juce::Colour border { 0xff232631 };
inline const juce::Colour text { 0xffe8eaf0 };
inline const juce::Colour muted { 0xff7c8293 };
inline const juce::Colour knobTrack { 0xff262a35 };
inline const juce::Colour segmentFill { 0xff1b1e26 };
}

// Module colours. Each plug-in assigns them to its own modules; keep one meaning per colour within a plug-in.
namespace palette
{
inline const juce::Colour violet { 0xffa78bfa };
inline const juce::Colour teal { 0xff2dd4bf };
inline const juce::Colour yellow { 0xfffacc15 };
inline const juce::Colour orange { 0xfffb923c };
inline const juce::Colour rose { 0xfffb7185 };
inline const juce::Colour blue { 0xff60a5fa };
inline const juce::Colour green { 0xff4ade80 };
inline const juce::Colour pink { 0xfff472b6 };
}

namespace sizes
{
inline constexpr float cardRadius = 10.0f;
inline constexpr float accentBar = 3.0f;
inline constexpr float pillRadius = 15.0f;
inline constexpr float segmentRadius = 6.0f;
inline constexpr int knobDiameter = 40;
inline constexpr int rowPitch = 62;     // from one control row to the next inside a card
inline constexpr int cardWidth = 128;
inline constexpr int cardPadding = 12;
inline constexpr int cardFirstRow = 48; // top of the first row, below the card title
inline constexpr int glyphGap = 22;     // between cards, holding a FlowGlyph
inline constexpr int pillHeight = 30;
inline constexpr int playBarHeight = 50;
}

// Inter for UI text, JetBrains Mono for values and numbers; both are embedded in this module.
namespace fonts
{
enum class Weight
{
    regular,
    medium,
    semiBold,
    bold
};

juce::Typeface::Ptr uiTypeface (Weight);
juce::Typeface::Ptr monoTypeface (bool medium = false);
juce::Font ui (float height, Weight = Weight::regular);
juce::Font mono (float height, bool medium = false);

// Letter spacing in pixels, as design tools give it, for a font of the given height.
juce::Font withTracking (juce::Font, float pixels);
}

// A plain card: the display panel and the base of ModuleCard.
void drawCard (juce::Graphics&, juce::Rectangle<float> bounds);

// A row of coloured dots with names, left to right from the area's left edge. Returns the width used.
struct LegendItem
{
    juce::Colour colour;
    juce::String name;
};
float drawLegend (juce::Graphics&, juce::Rectangle<float> area, const std::vector<LegendItem>& items);

// Text width for one line in a font, for layout.
float textWidth (const juce::Font&, const juce::String&);
}
