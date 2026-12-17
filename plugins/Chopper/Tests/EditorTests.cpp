#include <catch2/catch_test_macros.hpp>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

namespace
{
struct EditorFixture
{
    juce::ScopedJuceInitialiser_GUI juce;
    testing::TemporaryFolder folder;
    ChopperAudioProcessor processor;
    std::unique_ptr<ChopperAudioProcessorEditor> editor {
        dynamic_cast<ChopperAudioProcessorEditor*> (processor.createEditor())
    };

    juce::File writeFile (const char* name, double seconds, int channels = 1)
    {
        return testing::writeAudioFile (folder.directory.getChildFile (name),
                                        testing::makeSignal (channels, static_cast<int> (seconds * 44100.0), 44100.0), 44100.0);
    }

    // A 2 s loop with a hit every 0.25 s.
    juce::File writeLoop()
    {
        std::vector<double> hits;
        for (int step = 0; step < 8; ++step)
            hits.push_back (step * 0.25);
        return testing::writeAudioFile (folder.directory.getChildFile ("loop.wav"), testing::clickLoop (hits, 2.0, 44100.0), 44100.0);
    }
};

juce::MouseEvent mouseAt (juce::Component& component, juce::Point<float> position, juce::Point<float> downPosition,
                          juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), position, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
             &component, &component, now, downPosition, now, 1, position != downPosition };
}

// Presses at one x on the waveform's middle, drags to another and lets go.
void drag (juce::Component& component, float fromX, float toX, float y, juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
{
    const juce::Point<float> from { fromX, y };
    const juce::Point<float> to { toX, y };
    component.mouseDown (mouseAt (component, from, from, mods));
    component.mouseDrag (mouseAt (component, to, from, mods));
    component.mouseUp (mouseAt (component, to, from, mods.withoutMouseButtons()));
}
}

TEST_CASE ("Editor builds at its fixed size and tears down cleanly")
{
    EditorFixture f;
    REQUIRE (f.editor != nullptr);
    CHECK (f.editor->getWidth() == 910);
    CHECK (f.editor->getHeight() == 646);
    CHECK (f.editor->getSampleDisplay().getBounds() == f.editor->getDisplayBounds());
    f.editor.reset();
    CHECK (f.processor.getActiveEditor() == nullptr);
}

TEST_CASE ("With no sample the display asks for one")
{
    EditorFixture f;
    auto& display = f.editor->getSampleDisplay();
    CHECK (display.isShowingEmptyPrompt());
    CHECK (chopper::ui::SampleDisplay::emptyPrompt == "Drop a WAV, AIFF, MP3, FLAC or ALAC up to 10 s");
    CHECK (display.getPeaks().empty());
    CHECK (display.getLoadButton().isVisible());
}

TEST_CASE ("A loaded sample shows its name, details and waveform")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("amen_120.wav", 4.21, 2)).wasOk());
    f.editor->syncWithProcessor();

    auto& display = f.editor->getSampleDisplay();
    CHECK_FALSE (display.isShowingEmptyPrompt());
    CHECK (display.getTitleText() == "amen_120.wav");
    CHECK (display.getDetailText() == juce::String::fromUTF8 ("4.21 s \xc2\xb7 44.1 kHz \xc2\xb7 Stereo \xc2\xb7 ")
                                       + juce::String (f.processor.getSample()->onsets.size())
                                       + (f.processor.getSample()->onsets.size() == 1 ? " beat" : " beats"));

    // One min/max pair per pixel column, worked out once rather than on every paint.
    const auto& peaks = display.getPeaks();
    REQUIRE (peaks.size() == static_cast<size_t> (display.getWaveformArea().getWidth()));
    const auto* firstPeak = peaks.data();
    display.repaint();
    f.editor->syncWithProcessor();
    CHECK (display.getPeaks().data() == firstPeak);

    bool anyNonSilent = false;
    for (const auto& [low, high] : peaks)
    {
        CHECK (low <= high);
        anyNonSilent = anyNonSilent || high > 0.1f;
    }
    CHECK (anyNonSilent);
}

TEST_CASE ("A refused file shows its message and keeps the waveform")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("loop.wav", 1.0)).wasOk());
    CHECK (f.processor.loadFile (f.writeFile ("too long.wav", 10.5)).failed());
    f.editor->syncWithProcessor();

    auto& display = f.editor->getSampleDisplay();
    CHECK (display.getTitleText() == "loop.wav");
    CHECK (display.getErrorText().contains ("too long.wav"));
    CHECK (display.getErrorText().contains ("up to 10 s"));
}

TEST_CASE ("The window takes one dropped WAV, AIFF, MP3, FLAC or Apple Lossless file")
{
    EditorFixture f;
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.wav" }));
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.aiff" }));
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.mp3" }));
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.flac" }));
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.m4a" }));
    CHECK (f.editor->isInterestedInFileDrag ({ "/tmp/a.caf" }));
    CHECK_FALSE (f.editor->isInterestedInFileDrag ({ "/tmp/a.txt" }));
    CHECK_FALSE (f.editor->isInterestedInFileDrag ({ "/tmp/a.wav", "/tmp/b.wav" }));

    const auto file = f.writeFile ("dropped.wav", 0.5);
    f.editor->filesDropped ({ file.getFullPathName() }, 100, 100);
    REQUIRE (testing::waitForLoad (f.processor));
    f.editor->syncWithProcessor();
    CHECK (f.editor->getSampleDisplay().getTitleText() == "dropped.wav");
}

TEST_CASE ("Rewind and Play/Pause sit left of Load sample, and Play turns into Pause while playing")
{
    EditorFixture f;
    f.processor.prepareToPlay (44100.0, 256);
    auto& display = f.editor->getSampleDisplay();
    auto& play = display.getPlayButton();
    auto& rewind = display.getRewindButton();
    auto& load = display.getLoadButton();

    CHECK (play.getRight() < load.getX());
    CHECK (rewind.getRight() < play.getX());
    CHECK (play.getY() == load.getY());
    CHECK (rewind.getY() == load.getY());
    CHECK_FALSE (play.isEnabled()); // nothing to play yet
    CHECK_FALSE (rewind.isEnabled());

    REQUIRE (f.processor.loadFile (f.writeFile ("loop.wav", 2.0)).wasOk());
    f.editor->syncWithProcessor();
    CHECK (play.isEnabled());
    CHECK (rewind.isEnabled());
    CHECK_FALSE (play.showsPause());
    CHECK (play.getName() == "Play");

    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer noMidi;
    play.onClick();
    for (int i = 0; i < 4; ++i)
        f.processor.processBlock (buffer, noMidi);
    f.editor->syncWithProcessor();
    CHECK (f.processor.isPlaying());
    CHECK (play.showsPause());
    CHECK (play.getName() == "Pause");
    const double playingAt = display.getPlayhead();
    CHECK (playingAt > 0.0);

    play.onClick(); // Pause
    f.processor.processBlock (buffer, noMidi);
    f.editor->syncWithProcessor();
    CHECK_FALSE (f.processor.isPlaying());
    CHECK_FALSE (play.showsPause());
    CHECK (juce::exactlyEqual (display.getPlayhead(), playingAt)); // held where it stopped

    rewind.onClick();
    f.processor.processBlock (buffer, noMidi);
    f.editor->syncWithProcessor();
    CHECK (juce::exactlyEqual (display.getPlayhead(), 0.0));
    CHECK_FALSE (play.showsPause());
}

TEST_CASE ("The MIDI-in light shows notes from the host only")
{
    EditorFixture f;
    f.processor.prepareToPlay (44100.0, 256);
    REQUIRE (f.processor.loadFile (f.writeFile ("loop.wav", 1.0)).wasOk());
    auto& display = f.editor->getSampleDisplay();
    juce::AudioBuffer<float> buffer (2, 256);

    juce::MidiBuffer noMidi;
    display.getPlayButton().onClick();
    f.processor.processBlock (buffer, noMidi);
    f.editor->syncWithProcessor();
    CHECK_FALSE (display.isMidiLit());

    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 10);
    f.processor.processBlock (buffer, midi);
    f.editor->syncWithProcessor();
    CHECK (display.isMidiLit());
}

TEST_CASE ("The pad grid is laid out like a Drum Rack: pad 1 bottom left, pad 16 top right")
{
    EditorFixture f;
    auto& grid = f.editor->getPadGrid();
    CHECK (grid.getBounds().getY() > f.editor->getDisplayBounds().getBottom());

    const auto pad1 = grid.getPadBounds (0);
    const auto pad4 = grid.getPadBounds (3);
    const auto pad5 = grid.getPadBounds (4);
    const auto pad13 = grid.getPadBounds (12);
    const auto pad16 = grid.getPadBounds (15);
    CHECK (pad1.getX() == pad13.getX());
    CHECK (pad1.getY() > pad5.getY());     // rows go up
    CHECK (pad4.getY() == pad1.getY());
    CHECK (pad4.getX() > pad1.getX());     // columns go right
    CHECK (pad16.getY() == pad13.getY());
    CHECK (pad16.getRight() > pad13.getRight());
    for (int pad = 0; pad < chopper::numPads; ++pad)
    {
        CHECK (grid.getLocalBounds().contains (grid.getPadBounds (pad)));
        CHECK (grid.padAt (grid.getPadBounds (pad).getCentre()) == pad);
    }
    CHECK (grid.padAt ({ 2, 2 }) == -1);
}

TEST_CASE ("The grid shows each pad's slice, and R and G for reversed and gate pads")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("amen_120.wav", 4.21, 2)).wasOk());
    f.processor.state.getParameter ("pad3_direction")->setValueNotifyingHost (1.0f);
    f.processor.state.getParameter ("pad5_mode")->setValueNotifyingHost (1.0f);
    for (int pad = 1; pad < 9; ++pad)
        f.editor->getPadGrid().onPadDown (pad);
    f.editor->syncWithProcessor();

    auto& grid = f.editor->getPadGrid();
    CHECK (juce::exactlyEqual (grid.getPad (0).slice.length(), 0.5));
    CHECK (grid.getPad (2).reverse);
    CHECK_FALSE (grid.getPad (2).gate);
    CHECK (grid.getPad (4).gate);
    CHECK_FALSE (grid.getPad (8).slice.isEmpty());
    CHECK (grid.getPad (9).slice.isEmpty());

    const auto& slices = f.editor->getSampleDisplay().getSlices();
    CHECK (juce::exactlyEqual (slices[8].end, 4.21)); // no beats in this signal: 0.5 s chops, the last one cut
}

TEST_CASE ("Clicking a pad selects it, shows its settings and auditions it")
{
    EditorFixture f;
    f.processor.prepareToPlay (44100.0, 256);
    REQUIRE (f.processor.loadFile (f.writeFile ("amen_120.wav", 4.21, 2)).wasOk());
    auto& grid = f.editor->getPadGrid();
    auto& settings = f.editor->getPadSettings();
    CHECK (settings.getPad() == 0);
    CHECK (settings.getCard (0).getCardTitle() == "Pitch");
    CHECK (settings.getCard (1).getCardTitle() == "Play");
    CHECK (settings.getCard (2).getCardTitle() == "Amp");
    CHECK (settings.getCard (3).getCardTitle() == "Filter");

    grid.onPadDown (5);
    CHECK (grid.getSelectedPad() == 5);
    CHECK (settings.getPad() == 5);
    CHECK (f.processor.getSelectedPad() == 5);
    CHECK (f.editor->getSampleDisplay().getSelectedPad() == 5);
    for (int card = 0; card < 4; ++card)
        CHECK (settings.getCard (card).getPad() == 5);

    auto* cutoff = dynamic_cast<suite::KnobRow*> (settings.findControl (chopper::padParam::cutoff));
    REQUIRE (cutoff != nullptr);
    CHECK (cutoff->getParameterId() == "pad6_cutoff");
    auto* choke = dynamic_cast<suite::SegmentedControl*> (settings.findControl (chopper::padParam::choke));
    REQUIRE (choke != nullptr);
    CHECK (choke->getNumSegments() == 4);
    choke->selectSegment (2);
    CHECK (juce::exactlyEqual (f.processor.state.getRawParameterValue ("pad6_choke")->load(), 2.0f));

    // The click plays the pad, and the pad flashes.
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    f.processor.processBlock (buffer, midi);
    CHECK (buffer.getMagnitude (0, 256) > 0.0f);
    f.editor->syncWithProcessor();
    CHECK (grid.isLit (5));
    grid.onPadUp (5);

    // A reopened editor keeps the selection.
    f.editor.reset();
    f.editor.reset (dynamic_cast<ChopperAudioProcessorEditor*> (f.processor.createEditor()));
    CHECK (f.editor->getPadGrid().getSelectedPad() == 5);
    CHECK (f.editor->getPadSettings().getPad() == 5);
}

TEST_CASE ("MIDI hits flash their pads")
{
    EditorFixture f;
    f.processor.prepareToPlay (44100.0, 256);
    REQUIRE (f.processor.loadFile (f.writeFile ("loop.wav", 2.0)).wasOk());
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 38, 0.8f), 0);
    f.processor.processBlock (buffer, midi);
    f.editor->syncWithProcessor();
    CHECK (f.editor->getPadGrid().isLit (2));
    CHECK_FALSE (f.editor->getPadGrid().isLit (0));
}

TEST_CASE ("Clicking empty pads chops on the beats; the header shows the selected slice")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeLoop()).wasOk());
    auto& grid = f.editor->getPadGrid();
    auto& display = f.editor->getSampleDisplay();
    f.editor->syncWithProcessor();
    CHECK (display.getDetailText().endsWith ("8 beats"));
    CHECK_FALSE (grid.getPad (0).slice.isEmpty());
    CHECK (grid.getPad (1).slice.isEmpty());

    for (int pad = 0; pad < 8; ++pad)
    {
        grid.onPadDown (pad);
        grid.onPadUp (pad);
    }
    f.editor->syncWithProcessor();
    for (int pad = 0; pad < 8; ++pad)
    {
        INFO ("pad " << pad + 1);
        CHECK (std::abs (grid.getPad (pad).slice.start - pad * 0.25) < 0.005);
    }

    grid.onPadDown (5);
    grid.onPadUp (5);
    const auto readout = display.getReadout();
    REQUIRE (readout.size() == 3);
    CHECK (readout[0] == juce::String::fromUTF8 ("PAD 6 \xc2\xb7 F1"));
    CHECK (readout[1].startsWith ("1.2"));
    CHECK (readout[2].startsWith ("0.2"));

    grid.onPadSelected (12);
    CHECK (display.getReadout()[1] == "empty");
    CHECK (f.processor.getSlice (12).isEmpty()); // selecting by right-click doesn't make a slice

    grid.onClearSlice (5);
    CHECK (f.processor.getSlice (5).isEmpty());
    CHECK (grid.getPad (5).slice.isEmpty());
}

TEST_CASE ("The selected slice's handles drag its edges and body, snapping to beats unless Command is held")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeLoop()).wasOk());
    auto& display = f.editor->getSampleDisplay();
    f.processor.setSlice (0, { 0.5, 1.0 });
    f.editor->syncWithProcessor();
    const float y = static_cast<float> (display.getWaveformArea().getCentreY());
    const float pixelsPerSecond = static_cast<float> (display.getWaveformArea().getWidth()) / 2.0f;

    CHECK (display.handleAt ({ display.xForTime (0.5), y }) == chopper::SliceHandle::start);
    CHECK (display.handleAt ({ display.xForTime (1.0) + 3.0f, y }) == chopper::SliceHandle::end);
    CHECK (display.handleAt ({ display.xForTime (0.75), y }) == chopper::SliceHandle::body);
    CHECK_FALSE (display.handleAt ({ display.xForTime (1.5), y }).has_value());
    CHECK_FALSE (display.handleAt ({ display.xForTime (0.75), 2.0f }).has_value()); // above the waveform

    // The end dragged near the beat at 1.25 s lands on it (the beat is found within a few ms of it).
    drag (display, display.xForTime (1.0), display.xForTime (1.0) + 0.24f * pixelsPerSecond, y);
    const auto& onsets = f.processor.getSample()->onsets;
    CHECK (juce::exactlyEqual (f.processor.getSlice (0).end, onsets[5]));
    CHECK (juce::exactlyEqual (f.processor.getSlice (0).start, 0.5));

    // With Command held it goes where it's dropped.
    const auto command = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier);
    const float endX = display.xForTime (f.processor.getSlice (0).end);
    drag (display, endX, endX - 0.03f * pixelsPerSecond, y, command);
    CHECK (std::abs (f.processor.getSlice (0).end - (onsets[5] - 0.03)) < 2.0 / pixelsPerSecond);

    // With snapping off, too.
    display.getSnapButton().setToggleState (false, juce::sendNotificationSync);
    CHECK_FALSE (f.processor.getSnapToBeats());
    f.processor.setSlice (0, { 0.5, 1.0 });
    f.editor->syncWithProcessor();
    drag (display, display.xForTime (0.75), display.xForTime (0.75) + 0.23f * pixelsPerSecond, y);
    const auto moved = f.processor.getSlice (0);
    CHECK (std::abs (moved.start - 0.73) < 2.0 / pixelsPerSecond);
    CHECK (std::abs (moved.length() - 0.5) < 1.0e-9);
}

// Run explicitly: ChopperTests "[snapshot]"
TEST_CASE ("Write editor snapshots", "[.snapshot]")
{
    EditorFixture f;
    const auto write = [&f] (const char* path)
    {
        f.editor->syncWithProcessor();
        const auto image = f.editor->createComponentSnapshot (f.editor->getLocalBounds(), true, 2.0f);
        const juce::File file (path);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        REQUIRE (stream.openedOk());
        juce::PNGImageFormat png;
        REQUIRE (png.writeImageToStream (image, stream));
    };

    write ("/tmp/chopper_ui_empty.png");
    f.processor.loadFile (f.writeFile ("long_pad.wav", 12.0));
    write ("/tmp/chopper_ui_empty_error.png");
    REQUIRE (f.processor.loadFile (f.writeFile ("amen_120.wav", 4.21, 2)).wasOk());
    write ("/tmp/chopper_ui.png");
    f.processor.state.getParameter ("pad6_direction")->setValueNotifyingHost (1.0f);
    f.processor.state.getParameter ("pad5_mode")->setValueNotifyingHost (1.0f);
    f.processor.state.getParameter ("pad3_direction")->setValueNotifyingHost (1.0f);
    f.editor->getPadGrid().onPadDown (5);
    f.editor->getPadGrid().onPadUp (5);
    write ("/tmp/chopper_ui_pads.png");
    REQUIRE (f.processor.loadFile (f.writeLoop()).wasOk());
    for (int pad = 0; pad < 6; ++pad)
    {
        f.editor->getPadGrid().onPadDown (pad);
        f.editor->getPadGrid().onPadUp (pad);
    }
    write ("/tmp/chopper_ui_chopped.png");
    f.processor.prepareToPlay (44100.0, 256);
    f.processor.requestPlay();
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    for (int i = 0; i < 300; ++i)
        f.processor.processBlock (buffer, midi);
    write ("/tmp/chopper_ui_playing.png");
    f.processor.requestPause();
    f.processor.processBlock (buffer, midi);
    write ("/tmp/chopper_ui_paused.png");
    f.processor.loadFile (f.writeFile ("long_pad.wav", 12.0));
    write ("/tmp/chopper_ui_error.png");
}
