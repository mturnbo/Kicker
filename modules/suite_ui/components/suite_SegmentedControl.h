#pragma once

namespace suite
{
// A caption above a row of segments, one per choice of a choice parameter; clicking a segment selects it.
class SegmentedControl : public juce::Component
{
public:
    static constexpr int height = 52;

    SegmentedControl (juce::AudioProcessorValueTreeState& state, const juce::String& parameterId,
                      const juce::String& caption, juce::Colour accent);

    const juce::String& getParameterId() const { return parameterId; }
    int getNumSegments() const { return choices.size(); }
    int getSelectedIndex() const { return selected; }
    juce::Rectangle<int> getSegmentBounds (int index) const;
    void selectSegment (int index); // as a click does

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::String parameterId;
    juce::AudioParameterChoice& parameter;
    juce::StringArray choices;
    juce::String caption;
    juce::Colour accent;
    int selected = 0;
    juce::ParameterAttachment attachment;
};
}
