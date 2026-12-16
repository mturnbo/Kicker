#pragma once

#include <suite_ui/suite_ui.h>

#include "Pads.h"

namespace chopper::ui
{
// A module card that names the pad it shows ("PAD 6") at the right of its title.
class PadCard : public suite::ModuleCard
{
public:
    PadCard (int number, const juce::String& title, juce::Colour accent, int pad);
    int getPad() const { return pad; }
    void paint (juce::Graphics&) override;

private:
    int pad;
};

// The four settings cards for the selected pad: 01 PITCH, 02 PLAY, 03 AMP and 04 FILTER, each control attached
// to that pad's host parameter. Selecting another pad rebuilds them for it.
class PadSettingsPanel : public juce::Component
{
public:
    static constexpr int cardWidth = 124;
    static constexpr int cardGap = 8;

    explicit PadSettingsPanel (juce::AudioProcessorValueTreeState&);

    void showPad (int pad);
    int getPad() const { return pad; }
    PadCard& getCard (int index) { return *cards[static_cast<size_t> (index)]; }
    // The control attached to a parameter of the shown pad, such as padParam::cutoff; null if none.
    juce::Component* findControl (const char* parameterName) const;

    void resized() override;

private:
    PadCard& addCard (int index, const char* title, juce::Colour accent);
    void addKnob (PadCard&, const char* parameterName, const char* displayName);
    void addSegments (PadCard&, const char* parameterName, const char* caption);

    juce::AudioProcessorValueTreeState& state;
    int pad = -1;
    std::array<std::unique_ptr<PadCard>, 4> cards;
    std::vector<std::pair<juce::String, std::unique_ptr<juce::Component>>> controls; // by parameter name

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PadSettingsPanel)
};
}
