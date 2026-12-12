#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace kicker::ui
{
// The one place for Kicker's colours, sizes and drawing style.
namespace colours
{
inline const juce::Colour background { 0xff121418 };
inline const juce::Colour panel { 0xff1b1e24 };
inline const juce::Colour panelBorder { 0xff2b3039 };
inline const juce::Colour divider { 0xff262a32 };
inline const juce::Colour text { 0xffe7e9ed };
inline const juce::Colour muted { 0xff8b929e };
inline const juce::Colour accent { 0xff3d8bfd };
inline const juce::Colour track { 0xff323844 };
}

namespace sizes
{
inline constexpr float panelCorner = 8.0f;
inline constexpr int knobDiameter = 44;
inline constexpr float wordmarkHeight = 30.0f;
inline constexpr float panelTitleFont = 10.5f;
inline constexpr float labelFont = 12.0f;
inline constexpr float valueFont = 11.0f;
inline constexpr float valueFieldWidthRatio = 0.6f; // of the knob's column
inline constexpr int valueFieldHeight = 17;
inline constexpr float valueFieldCorner = 4.0f;
}

juce::Font font (float height, bool bold = false);

// Racing Sans One (SIL OFL 1.1, embedded from Resources/Fonts), used only for the KICKER wordmark.
juce::Typeface::Ptr wordmarkTypeface();
juce::Font wordmarkFont();
void drawPanel (juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& title);

class KickerLookAndFeel : public juce::LookAndFeel_V4
{
public:
    KickerLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool isMouseOverButton, bool isButtonDown) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getPopupMenuFont() override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};
}
