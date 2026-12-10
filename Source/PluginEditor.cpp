#include "PluginEditor.h"
#include "PluginProcessor.h"

KickerAudioProcessorEditor::KickerAudioProcessorEditor (KickerAudioProcessor& p)
    : AudioProcessorEditor (&p)
{
    setSize (760, 584);
}

void KickerAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff141414));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (48.0f, juce::Font::bold));
    g.drawFittedText ("KICKER", getLocalBounds(), juce::Justification::centred, 1);
}
