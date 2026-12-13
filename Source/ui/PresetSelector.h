#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace kicker::ui
{
// The preset name box in the header. Draws like a combo box and opens a menu built by the editor.
class PresetSelector : public juce::Component
{
public:
    PresetSelector();

    void setPresetName (const juce::String& name, bool modified);
    juce::String getDisplayedText() const;

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::String presetName;
    bool isModified = false;
};
}
