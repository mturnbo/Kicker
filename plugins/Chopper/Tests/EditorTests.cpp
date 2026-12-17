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

namespace
{
juce::MouseWheelDetails wheel (float deltaX, float deltaY)
{
    juce::MouseWheelDetails details {};
    details.deltaX = deltaX;
    details.deltaY = deltaY;
    return details;
}
}

TEST_CASE ("The waveform maps time to x through the view, and zooms around a point")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("two.wav", 2.0)).wasOk());
    f.editor->syncWithProcessor();
    auto& display = f.editor->getSampleDisplay();
    const auto area = display.getWaveformArea().toFloat();

    // Whole sample by default.
    CHECK_FALSE (display.isZoomedIn());
    CHECK (juce::exactlyEqual (display.getViewLength(), 2.0));
    CHECK (std::abs (display.xForTime (0.0) - area.getX()) < 1.0e-3f);
    CHECK (std::abs (display.xForTime (2.0) - area.getRight()) < 1.0e-3f);
    CHECK (display.getOverviewArea().isEmpty());
    CHECK_FALSE (display.getFitButton().isEnabled());

    // 0.5 s from 1.0 s: x and time map both ways.
    display.setView (1.0, 0.5);
    CHECK (display.isZoomedIn());
    CHECK (std::abs (display.xForTime (1.0) - area.getX()) < 1.0e-3f);
    CHECK (std::abs (display.xForTime (1.25) - area.getCentreX()) < 1.0e-3f);
    CHECK (std::abs (display.timeForX (area.getRight()) - 1.5) < 1.0e-9);
    for (const double t : { 1.1, 1.37, 1.49 })
        CHECK (std::abs (display.timeForX (display.xForTime (t)) - t) < 1.0e-6);
    CHECK_FALSE (display.getOverviewArea().isEmpty());
    CHECK (display.getFitButton().isEnabled());
    // One peak per column still, from the cache.
    CHECK (display.getPeaks().size() == static_cast<size_t> (area.getWidth()));

    // Zooming keeps the time under the pointer where it was.
    const float x = area.getX() + 200.0f;
    const double before = display.timeForX (x);
    display.zoomAround (before, 0.25);
    CHECK (std::abs (display.getViewLength() - 0.125) < 1.0e-9);
    CHECK (std::abs (display.timeForX (x) - before) < 1.0e-9);
    display.zoomAround (before, 3.0);
    CHECK (std::abs (display.timeForX (x) - before) < 1.0e-9);

    // Limits: no further in than 64 samples, no further out than the whole sample, never past either end.
    display.zoomAround (1.0, 1.0e-6);
    CHECK (std::abs (display.getViewLength() - 64.0 / 44100.0) < 1.0e-12);
    CHECK_FALSE (display.getZoomInButton().isEnabled());
    CHECK (display.isShowingSamples()); // 64 samples over the width: drawn as a line
    CHECK (display.getPeaks().empty());
    display.zoomAround (1.0, 1.0e6);
    CHECK (juce::exactlyEqual (display.getViewLength(), 2.0));
    CHECK (juce::exactlyEqual (display.getViewStart(), 0.0));
    display.setView (1.8, 0.5);
    CHECK (juce::exactlyEqual (display.getViewStart(), 1.5));
    display.scrollBy (-5.0);
    CHECK (juce::exactlyEqual (display.getViewStart(), 0.0));
    display.scrollBy (0.25);
    CHECK (juce::exactlyEqual (display.getViewStart(), 0.25));

    // The buttons.
    display.getZoomInButton().onClick();
    CHECK (std::abs (display.getViewLength() - 0.25) < 1.0e-9);
    CHECK (std::abs (display.getViewStart() - 0.375) < 1.0e-9); // around the centre
    display.getZoomOutButton().onClick();
    CHECK (std::abs (display.getViewLength() - 0.5) < 1.0e-9);
    display.getFitButton().onClick();
    CHECK_FALSE (display.isZoomedIn());

    // A new sample shows whole.
    display.setView (0.5, 0.1);
    REQUIRE (f.processor.loadFile (f.writeFile ("three.wav", 3.0)).wasOk());
    f.editor->syncWithProcessor();
    CHECK (juce::exactlyEqual (display.getViewLength(), 3.0));
}

TEST_CASE ("Pinch and Command-scroll zoom at the pointer; a sideways swipe and Shift-scroll scroll")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("two.wav", 2.0)).wasOk());
    f.editor->syncWithProcessor();
    auto& display = f.editor->getSampleDisplay();
    const auto area = display.getWaveformArea().toFloat();
    const juce::Point<float> point { area.getX() + 300.0f, area.getCentreY() };
    const double under = display.timeForX (point.x);

    display.mouseMagnify (mouseAt (display, point, point), 2.0f);
    CHECK (std::abs (display.getViewLength() - 1.0) < 1.0e-9);
    CHECK (std::abs (display.timeForX (point.x) - under) < 1.0e-9);

    const auto command = juce::ModifierKeys (juce::ModifierKeys::commandModifier);
    display.mouseWheelMove (mouseAt (display, point, point, command), wheel (0.0f, 0.25f));
    CHECK (std::abs (display.getViewLength() - 0.5) < 1.0e-9);
    CHECK (std::abs (display.timeForX (point.x) - under) < 1.0e-9);

    const double start = display.getViewStart();
    display.mouseWheelMove (mouseAt (display, point, point, {}), wheel (-0.2f, 0.0f));
    CHECK (std::abs (display.getViewStart() - (start + 0.2 * 0.5 * 0.5)) < 1.0e-9);
    display.mouseWheelMove (mouseAt (display, point, point, juce::ModifierKeys (juce::ModifierKeys::shiftModifier)), wheel (0.0f, 0.2f));
    CHECK (std::abs (display.getViewStart() - start) < 1.0e-9);
    // A plain vertical scroll does nothing to the view.
    display.mouseWheelMove (mouseAt (display, point, point, {}), wheel (0.0f, 0.5f));
    CHECK (std::abs (display.getViewStart() - start) < 1.0e-9);
}

TEST_CASE ("Double-clicking the selected slice frames it; the overview strip scrolls the view")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("two.wav", 2.0)).wasOk());
    f.processor.setSlice (0, { 0.5, 0.7 });
    f.editor->syncWithProcessor();
    auto& display = f.editor->getSampleDisplay();
    const float y = static_cast<float> (display.getWaveformArea().getCentreY());

    const juce::Point<float> inSlice { display.xForTime (0.6), y };
    display.mouseDoubleClick (mouseAt (display, inSlice, inSlice));
    CHECK (std::abs (display.getViewStart() - 0.48) < 1.0e-9);
    CHECK (std::abs (display.getViewLength() - 0.24) < 1.0e-9);
    CHECK (std::abs (display.xForTime (0.5) - display.getWaveformArea().getX() - display.getWaveformArea().getWidth() / 12.0f) < 0.01f);
    CHECK (display.getReadout()[1] == juce::String::fromUTF8 ("0.500 s \xe2\x86\x92 0.700 s")); // ms while zoomed

    // A tiny slice is framed at the closest zoom, centred.
    f.processor.setSlice (1, { 1.0, 1.0001 });
    f.editor->getPadGrid().onPadSelected (1);
    display.zoomToSelectedSlice();
    CHECK (std::abs (display.getViewLength() - 64.0 / 44100.0) < 1.0e-12);
    CHECK (std::abs (display.getViewStart() + display.getViewLength() / 2.0 - 1.00005) < 1.0e-9);

    // Selecting a pad whose slice is out of view scrolls to it, keeping the zoom.
    display.setView (0.0, 0.2);
    f.editor->getPadGrid().onPadSelected (0);
    CHECK (std::abs (display.getViewStart() - 0.5) < 1.0e-9);
    CHECK (std::abs (display.getViewLength() - 0.2) < 1.0e-9);

    // Dragging the overview's window scrolls by the same share of the sample.
    const auto overview = display.getOverviewArea().toFloat();
    REQUIRE_FALSE (overview.isEmpty());
    const float windowX = overview.getX() + overview.getWidth() * 0.3f; // 0.6 s, inside the window
    drag (display, windowX, windowX + overview.getWidth() * 0.25f, overview.getCentreY());
    CHECK (std::abs (display.getViewStart() - 1.0) < 1.0e-6);
    // Clicking outside the window centres the view there.
    const juce::Point<float> nearStart { overview.getX() + 2.0f, overview.getCentreY() };
    display.mouseDown (mouseAt (display, nearStart, nearStart));
    display.mouseUp (mouseAt (display, nearStart, nearStart));
    CHECK (juce::exactlyEqual (display.getViewStart(), 0.0));

    // Double-clicking outside the slice shows the whole sample.
    const juce::Point<float> outside { display.xForTime (0.15), y };
    display.mouseDoubleClick (mouseAt (display, outside, outside));
    CHECK_FALSE (display.isZoomedIn());
    CHECK (display.getReadout()[1] == juce::String::fromUTF8 ("0.50 s \xe2\x86\x92 0.70 s"));
}

TEST_CASE ("Zoomed in, handles move by smaller steps and snap only within 8 px on screen")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeLoop()).wasOk());
    auto& display = f.editor->getSampleDisplay();
    const auto& onsets = f.processor.getSample()->onsets;
    REQUIRE (onsets.size() == 8);
    f.processor.setSlice (0, { 0.5, 1.0 });
    f.editor->syncWithProcessor();
    const float y = static_cast<float> (display.getWaveformArea().getCentreY());

    // 15 ms short of a beat: within 8 px of it at Fit (about 6 px), so it snaps...
    const double target = onsets[5] - 0.015;
    drag (display, display.xForTime (1.0), display.xForTime (target), y);
    CHECK (juce::exactlyEqual (f.processor.getSlice (0).end, onsets[5]));

    // ...but zoomed to 0.1 s across, 15 ms is over 100 px, so it goes where it's dropped, to the pixel.
    f.processor.setSlice (0, { 0.5, 1.0 });
    f.editor->syncWithProcessor();
    display.setView (0.95, 0.1);
    drag (display, display.xForTime (1.0), display.xForTime (1.0) + 10.0f, y);
    const double step = 0.1 / display.getWaveformArea().getWidth();
    CHECK (std::abs (f.processor.getSlice (0).end - (1.0 + 10.0 * step)) < 1.0e-6);
}

TEST_CASE ("Dragging a handle past the edge of a zoomed-in view scrolls the view along")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("two.wav", 2.0)).wasOk());
    f.processor.setSnapToBeats (false);
    f.processor.setSlice (0, { 0.5, 1.0 });
    f.editor->syncWithProcessor();
    auto& display = f.editor->getSampleDisplay();
    display.setView (0.8, 0.25);
    const auto area = display.getWaveformArea().toFloat();
    const float y = area.getCentreY();

    const juce::Point<float> from { display.xForTime (1.0), y };
    const juce::Point<float> to { area.getRight() - 2.0f, y };
    display.mouseDown (mouseAt (display, from, from));
    display.mouseDrag (mouseAt (display, to, from));
    const double endBefore = f.processor.getSlice (0).end;
    for (int step = 0; step < 10; ++step)
        display.autoScrollStep();
    CHECK (display.getViewStart() > 0.8);
    CHECK (f.processor.getSlice (0).end > endBefore); // the handle stays under the mouse as the view moves
    CHECK (std::abs (display.xForTime (f.processor.getSlice (0).end) - to.x) < 1.0f);
    display.mouseUp (mouseAt (display, to, from));

    // Stopped: further steps do nothing.
    const double start = display.getViewStart();
    display.autoScrollStep();
    CHECK (juce::exactlyEqual (display.getViewStart(), start));
}

TEST_CASE ("A new sample arriving mid-drag cancels the drag")
{
    EditorFixture f;
    REQUIRE (f.processor.loadFile (f.writeFile ("two.wav", 2.0)).wasOk());
    f.processor.setSnapToBeats (false);
    f.processor.setSlice (0, { 0.5, 1.0 });
    f.editor->syncWithProcessor();
    auto& display = f.editor->getSampleDisplay();
    display.setView (0.8, 0.25);
    const float y = display.getWaveformArea().toFloat().getCentreY();
    const juce::Point<float> from { display.xForTime (1.0), y };
    const juce::Point<float> to { display.getWaveformArea().toFloat().getRight() - 2.0f, y };
    display.mouseDown (mouseAt (display, from, from));
    display.mouseDrag (mouseAt (display, to, from));

    // A load finishes while the mouse is still down.
    REQUIRE (f.processor.loadFile (f.writeFile ("three.wav", 3.0)).wasOk());
    const auto loaded = f.processor.getSlice (0);
    f.editor->syncWithProcessor();
    display.autoScrollStep();
    display.mouseDrag (mouseAt (display, from, from));
    display.mouseUp (mouseAt (display, from, from));
    CHECK (juce::exactlyEqual (f.processor.getSlice (0).start, loaded.start));
    CHECK (juce::exactlyEqual (f.processor.getSlice (0).end, loaded.end));
    CHECK (juce::exactlyEqual (display.getSlices()[0].end, loaded.end));
    CHECK_FALSE (display.isZoomedIn());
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
    f.editor->getSampleDisplay().zoomToSelectedSlice();
    write ("/tmp/chopper_ui_zoomed.png");
    f.editor->getSampleDisplay().setView (0.75, 0.004);
    write ("/tmp/chopper_ui_zoomed_samples.png");
    f.editor->getSampleDisplay().showWholeSample();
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
