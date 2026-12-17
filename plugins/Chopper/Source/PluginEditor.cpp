#include "PluginEditor.h"
#include "PluginProcessor.h"

namespace
{
// Layout, in plug-in pixels.
const juce::Rectangle<int> headerBounds { 16, 11, 878, 30 };
const juce::Rectangle<int> displayBounds { 16, 56, 878, 210 };
const juce::Rectangle<int> padGridBounds { 16, 281, 342, 320 };
const juce::Rectangle<int> padSettingsBounds { 374, 281, 520, 320 };
const juce::Rectangle<int> hintBounds { 16, 606, 878, 30 };
constexpr double flashMs = 120.0;
}

ChopperAudioProcessorEditor::ChopperAudioProcessorEditor (ChopperAudioProcessor& p)
    : AudioProcessorEditor (&p),
      chopperProcessor (p),
      header ("CHOPPER", chopper::ui::wordmarkFont(), "v" JucePlugin_VersionString),
      padSettings (p.state)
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

    padGrid.onPadDown = [this] (int pad)
    {
        // An empty pad gets its slice on its first click: from where the pad below it ends, to the next beat.
        chopperProcessor.assignDefaultSlice (pad);
        selectPad (pad);
        chopperProcessor.startAudition (pad);
    };
    padGrid.onPadSelected = [this] (int pad) { selectPad (pad); };
    padGrid.onClearSlice = [this] (int pad)
    {
        chopperProcessor.clearSlice (pad);
        syncWithProcessor();
    };

    display.onSliceDragged = [this] (int pad, chopper::Slice slice)
    {
        chopperProcessor.setSliceForSample (pad, slice, display.getSample().get());
    };
    display.onSliceDragEnded = [this] { chopperProcessor.notifyStateChanged(); };
    display.getSnapButton().onClick = [this] { chopperProcessor.setSnapToBeats (display.getSnapButton().getToggleState()); };
    padGrid.onPadUp = [this] (int pad) { chopperProcessor.stopAudition (pad); };
    addAndMakeVisible (padGrid);
    addAndMakeVisible (padSettings);
    for (int pad = 0; pad < chopper::numPads; ++pad)
        lastPadHits[static_cast<size_t> (pad)] = p.getPadHitCount (pad);
    selectPad (p.getSelectedPad());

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
    g.drawText (juce::String::fromUTF8 ("Click pads in order to chop on the beats  \xc2\xb7  Drag handles, \xe2\x8c\x98 to skip snapping  \xc2\xb7  "
                                        "Pinch or \xe2\x8c\x98-scroll to zoom, double-click a slice to frame it  \xc2\xb7  Right-click a pad to clear it"),
                hintBounds, juce::Justification::centred);
}

void ChopperAudioProcessorEditor::resized()
{
    header.setBounds (headerBounds);
    display.setBounds (displayBounds);
    padGrid.setBounds (padGridBounds);
    padSettings.setBounds (padSettingsBounds);
}

void ChopperAudioProcessorEditor::selectPad (int pad)
{
    chopperProcessor.setSelectedPad (pad);
    padGrid.setSelectedPad (pad);
    padSettings.showPad (pad);
    display.setSlices (chopperProcessor.getSlices(), pad);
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
    display.setSnapToBeats (chopperProcessor.getSnapToBeats());

    const auto slices = chopperProcessor.getSlices();
    display.setSlices (slices, padGrid.getSelectedPad());

    std::array<chopper::ui::PadGrid::PadInfo, chopper::numPads> pads;
    for (int pad = 0; pad < chopper::numPads; ++pad)
    {
        const auto index = static_cast<size_t> (pad);
        const auto value = [&] (const char* name) { return chopperProcessor.state.getRawParameterValue (chopper::padParameterId (pad, name))->load(); };
        pads[index] = { slices[index], value (chopper::padParam::direction) > 0.5f, value (chopper::padParam::mode) > 0.5f };

        if (const auto hits = chopperProcessor.getPadHitCount (pad); hits != lastPadHits[index])
        {
            lastPadHits[index] = hits;
            padLitUntil[index] = now + flashMs;
        }
        padGrid.setLit (pad, now < padLitUntil[index]);
    }
    padGrid.setPads (pads);
}
