// Builds and runs suite_ui on its own: no Kicker sources or include paths, only the module and JUCE.
// If the module ever needs a Kicker header or parameter ID, this target stops compiling.

#include <suite_ui/suite_ui.h>

#include <iostream>

namespace
{
class DemoProcessor : public juce::AudioProcessor
{
public:
    DemoProcessor() : state (*this, nullptr, "demo", makeLayout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "gain", 1 }, "Gain", 0.0f, 1.0f, 0.5f));
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode",
                                                                  juce::StringArray { "A", "B", "C" }, 0));
        return layout;
    }

    const juce::String getName() const override { return "Demo"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::AudioProcessorValueTreeState state;
};

int check (bool condition, const char* what)
{
    if (! condition)
        std::cerr << "FAILED: " << what << "\n";
    return condition ? 0 : 1;
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    DemoProcessor processor;
    suite::SuiteLookAndFeel lookAndFeel;

    juce::Component root;
    root.setLookAndFeel (&lookAndFeel);
    root.setSize (400, 460);

    suite::Header header ("DEMO", suite::fonts::ui (24.0f, suite::fonts::Weight::bold), "v1.0.0");
    suite::ModuleCard card (1, "Gain", suite::palette::green);
    suite::KnobRow knob (processor.state, "gain", "Gain", suite::palette::green);
    suite::SegmentedControl mode (processor.state, "mode", "Mode", suite::palette::green);
    suite::FlowGlyph glyph (suite::FlowGlyph::Kind::chevron);
    suite::PlayBar playBar ("Play", "click to audition");
    card.addRow (knob, suite::KnobRow::height);
    card.addRow (mode, suite::SegmentedControl::height);
    root.addAndMakeVisible (header);
    root.addAndMakeVisible (card);
    root.addAndMakeVisible (glyph);
    root.addAndMakeVisible (playBar);
    header.setBounds (0, 0, 400, 30);
    card.setBounds (10, 40, suite::sizes::cardWidth, suite::ModuleCard::heightFor (2));
    glyph.setBounds (card.getRight(), 40, suite::sizes::glyphGap, card.getHeight());
    playBar.setBounds (10, 400, 380, suite::sizes::playBarHeight);

    int failures = 0;
    failures += check (suite::fonts::uiTypeface (suite::fonts::Weight::bold)->getName().contains ("Inter"), "Inter is embedded");
    failures += check (suite::fonts::monoTypeface()->getName().contains ("JetBrains Mono"), "JetBrains Mono is embedded");

    const auto image = root.createComponentSnapshot (root.getLocalBounds());
    failures += check (image.isValid(), "everything paints");

    mode.selectSegment (2);
    failures += check (processor.state.getParameter ("mode")->getValue() > 0.99f, "segmented control sets its parameter");

    root.setLookAndFeel (nullptr);
    std::cout << (failures == 0 ? "suite_ui works on its own" : "suite_ui standalone check failed") << "\n";
    return failures == 0 ? 0 : 1;
}
