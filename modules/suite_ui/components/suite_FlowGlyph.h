#pragma once

namespace suite
{
// The mark between two cards: a chevron where the signal passes through, a plus where two signals are summed.
class FlowGlyph : public juce::Component
{
public:
    enum class Kind
    {
        chevron,
        plus
    };

    explicit FlowGlyph (Kind);
    Kind getKind() const { return kind; }

    void paint (juce::Graphics&) override;

private:
    Kind kind;
};
}
