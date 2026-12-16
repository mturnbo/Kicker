#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
// Layout, in plug-in pixels. The pads and segment controls will fill the area under the display.
const juce::Rectangle<int> headerBounds { 16, 11, 878, 30 };
const juce::Rectangle<int> displayBounds { 16, 56, 878, 210 };
const juce::Rectangle<int> hintBounds { 16, 610, 878, 30 };
}

ChopperAudioProcessorEditor::ChopperAudioProcessorEditor (ChopperAudioProcessor& p)
    : AudioProcessorEditor (&p),
      chopperProcessor (p),
      header ("CHOPPER", chopper::ui::wordmarkFont(), "v" JucePlugin_VersionString)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (false);

    // Presets come later; Chopper has no factory presets, so the pill shows the current sound as Init.
    auto& pill = header.getPresetPill();
    pill.setPreset ("Init", false, false);
    pill.getPreviousButton().setVisible (false);
    pill.getNextButton().setVisible (false);
    addAndMakeVisible (header);

    display.getLoadButton().onClick = [this] { chooseFile(); };
    addAndMakeVisible (display);

    display.getPlayButton().onClick = [this]
    {
        if (chopperProcessor.isPlaying())
            chopperProcessor.requestPause();
        else
            chopperProcessor.requestPlay();
    };
    display.getRewindButton().onClick = [this] { chopperProcessor.requestRewind(); };
    lastMidiNoteCount = p.getMidiNoteCount();

    syncWithProcessor();
    setSize (width, height);
    startTimerHz (30);
}

ChopperAudioProcessorEditor::~ChopperAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

juce::Rectangle<int> ChopperAudioProcessorEditor::getDisplayBounds() const
{
    return displayBounds;
}

void ChopperAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (suite::colours::background);

    g.setColour (suite::colours::muted);
    g.setFont (suite::fonts::ui (11.0f));
    g.drawText (juce::String::fromUTF8 ("Load sample\xe2\x80\xa6 or drop a WAV, AIFF, MP3, FLAC or Apple Lossless file up to 10 s  \xc2\xb7  Press Play or send any MIDI note to hear it"),
                hintBounds, juce::Justification::centred);
}

void ChopperAudioProcessorEditor::resized()
{
    header.setBounds (headerBounds);
    display.setBounds (displayBounds);
}

void ChopperAudioProcessorEditor::chooseFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File(), "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.m4a;*.caf");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safeThis = juce::Component::SafePointer (this)] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();
                                  if (safeThis != nullptr && file != juce::File())
                                      safeThis->chopperProcessor.loadFileAsync (file);
                              });
}

bool ChopperAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() == 1 && chopper::isSupportedSampleFile (juce::File (files[0]));
}

void ChopperAudioProcessorEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    display.setDragHover (true);
}

void ChopperAudioProcessorEditor::fileDragExit (const juce::StringArray&)
{
    display.setDragHover (false);
}

void ChopperAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    display.setDragHover (false);
    if (isInterestedInFileDrag (files))
        chopperProcessor.loadFileAsync (juce::File (files[0]));
}

void ChopperAudioProcessorEditor::timerCallback()
{
    syncWithProcessor();
}

void ChopperAudioProcessorEditor::syncWithProcessor()
{
    display.setSample (chopperProcessor.getSample());
    display.setError (chopperProcessor.getLoadError());
    display.setLoading (chopperProcessor.isLoading());
    display.setPlayhead (chopperProcessor.getPlayheadSeconds());
    chopperProcessor.freeReplacedSamples();

    display.setPlaying (chopperProcessor.isPlaying());

    const double now = juce::Time::getMillisecondCounterHiRes();
    if (const auto notes = chopperProcessor.getMidiNoteCount(); notes != lastMidiNoteCount)
    {
        lastMidiNoteCount = notes;
        midiLitUntil = now + 150.0;
    }
    display.setMidiLit (now < midiLitUntil);
}
