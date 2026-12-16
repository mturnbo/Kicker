#pragma once

namespace suite
{
// The preset browser in the header: < name > in a pill, with a FACTORY or USER badge.
// The arrows step through presets; clicking the name calls onNameClicked, which usually opens a menu.
class PresetPill : public juce::Component
{
public:
    class ChevronButton : public juce::Button
    {
    public:
        ChevronButton (const juce::String& name, bool pointsLeft);
        void paintButton (juce::Graphics&, bool isMouseOverButton, bool isButtonDown) override;

    private:
        bool pointsLeft;
    };

    PresetPill();

    void setPreset (const juce::String& name, bool modified, bool isFactory);
    juce::String getDisplayedText() const;
    juce::String getBadgeText() const { return factory ? "FACTORY" : "USER"; }

    juce::Button& getPreviousButton() { return previousButton; }
    juce::Button& getNextButton() { return nextButton; }
    juce::Rectangle<int> getNameArea() const;

    std::function<void()> onPrevious;
    std::function<void()> onNext;
    std::function<void()> onNameClicked;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    ChevronButton previousButton { "Previous preset", true };
    ChevronButton nextButton { "Next preset", false };
    juce::String presetName;
    bool isModified = false;
    bool factory = true;
    bool nameHovered = false;
};
}
