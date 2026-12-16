#pragma once

namespace suite
{
// The top row: the plug-in's wordmark on the left (in its own font), a centred PresetPill, and the version
// in mono on the right.
class Header : public juce::Component
{
public:
    Header (const juce::String& wordmark, juce::Font wordmarkFont, const juce::String& version);

    PresetPill& getPresetPill() { return pill; }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int pillWidth = 298;

private:
    juce::String wordmark;
    juce::Font wordmarkFont;
    juce::String version;
    PresetPill pill;
};
}
