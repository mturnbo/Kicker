namespace suite
{
namespace fonts
{
namespace
{
juce::Typeface::Ptr load (const char* data, int size)
{
    return juce::Typeface::createSystemTypefaceFor (data, static_cast<size_t> (size));
}
}

juce::Typeface::Ptr uiTypeface (Weight weight)
{
    static const juce::Typeface::Ptr regular = load (SuiteUiFonts::InterRegular_ttf, SuiteUiFonts::InterRegular_ttfSize);
    static const juce::Typeface::Ptr medium = load (SuiteUiFonts::InterMedium_ttf, SuiteUiFonts::InterMedium_ttfSize);
    static const juce::Typeface::Ptr semiBold = load (SuiteUiFonts::InterSemiBold_ttf, SuiteUiFonts::InterSemiBold_ttfSize);
    static const juce::Typeface::Ptr bold = load (SuiteUiFonts::InterBold_ttf, SuiteUiFonts::InterBold_ttfSize);

    switch (weight)
    {
        case Weight::medium: return medium;
        case Weight::semiBold: return semiBold;
        case Weight::bold: return bold;
        case Weight::regular: break;
    }
    return regular;
}

juce::Typeface::Ptr monoTypeface (bool medium)
{
    static const juce::Typeface::Ptr regular = load (SuiteUiFonts::JetBrainsMonoRegular_ttf, SuiteUiFonts::JetBrainsMonoRegular_ttfSize);
    static const juce::Typeface::Ptr mediumFace = load (SuiteUiFonts::JetBrainsMonoMedium_ttf, SuiteUiFonts::JetBrainsMonoMedium_ttfSize);
    return medium ? mediumFace : regular;
}

juce::Font ui (float height, Weight weight)
{
    return juce::Font (juce::FontOptions (uiTypeface (weight)).withHeight (height));
}

juce::Font mono (float height, bool medium)
{
    return juce::Font (juce::FontOptions (monoTypeface (medium)).withHeight (height));
}

juce::Font withTracking (juce::Font font, float pixels)
{
    return font.withExtraKerningFactor (pixels / font.getHeight());
}
}

void drawCard (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    g.setColour (colours::card);
    g.fillRoundedRectangle (bounds, sizes::cardRadius);
    g.setColour (colours::border);
    g.drawRoundedRectangle (bounds.reduced (0.5f), sizes::cardRadius, 1.0f);
}

float textWidth (const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidth (font, text);
}

float drawLegend (juce::Graphics& g, juce::Rectangle<float> area, const std::vector<LegendItem>& items)
{
    const auto font = fonts::ui (11.0f);
    const float dot = 7.0f;
    float x = area.getX();
    g.setFont (font);

    for (const auto& item : items)
    {
        g.setColour (item.colour);
        g.fillEllipse (juce::Rectangle<float> (dot, dot).withCentre ({ x + dot * 0.5f, area.getCentreY() }));
        x += dot + 5.0f;

        const float width = textWidth (font, item.name) + 1.0f;
        g.setColour (colours::muted);
        g.drawText (item.name, juce::Rectangle<float> (x, area.getY(), width, area.getHeight()), juce::Justification::centredLeft);
        x += width + 10.0f;
    }

    return x - area.getX();
}
}
