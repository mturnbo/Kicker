#pragma once

namespace suite
{
// A caption above a row of segments, one per choice of a choice parameter; clicking a segment selects it.
// Screen readers see a group of radio buttons named after the caption, with the selected one checked.
class SegmentedControl : public juce::Component
{
public:
    class Segment : public juce::Button
    {
    public:
        Segment (const juce::String& name, juce::Colour accent);
        void paintButton (juce::Graphics&, bool isMouseOverButton, bool isButtonDown) override;

    private:
        juce::Colour accent;
    };

    static constexpr int height = 52;

    SegmentedControl (juce::AudioProcessorValueTreeState& state, const juce::String& parameterId,
                      const juce::String& caption, juce::Colour accent);

    const juce::String& getParameterId() const { return parameterId; }
    int getNumSegments() const { return choices.size(); }
    int getSelectedIndex() const { return selected; }
    juce::Rectangle<int> getSegmentBounds (int index) const;
    Segment& getSegment (int index) { return *segments[static_cast<size_t> (index)]; }
    void selectSegment (int index); // as a click does

    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    void showSelection();

    juce::String parameterId;
    juce::AudioParameterChoice& parameter;
    juce::StringArray choices;
    juce::String caption;
    juce::Colour accent;
    int selected = 0;
    std::vector<std::unique_ptr<Segment>> segments;
    juce::ParameterAttachment attachment;
};
}
