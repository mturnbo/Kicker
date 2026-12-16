#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <set>

#include <CoreFoundation/CoreFoundation.h>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

namespace
{
using Catch::Matchers::WithinAbs;

struct EditorFixture
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    testing::TemporaryPresetFolder presetFolder;
    bool usesTemporaryPresets = (processor.presets.setUserDirectory (presetFolder.directory), true);
    std::unique_ptr<KickerAudioProcessorEditor> editor {
        dynamic_cast<KickerAudioProcessorEditor*> (processor.createEditor())
    };
};
}

TEST_CASE ("Editor builds at its fixed size and tears down cleanly")
{
    EditorFixture f;
    REQUIRE (f.editor != nullptr);
    CHECK (f.editor->getWidth() == 910);
    CHECK (f.editor->getHeight() == 646);
    f.editor.reset();
    CHECK (f.processor.getActiveEditor() == nullptr);
}

TEST_CASE ("Every parameter has exactly one control attached to it")
{
    EditorFixture f;

    std::multiset<juce::String> controlIds;
    for (const auto& knob : f.editor->getKnobs())
        controlIds.insert (knob->getParameterId());
    controlIds.insert (f.editor->getDriveModeControl().getParameterId());

    std::multiset<juce::String> parameterIds;
    for (auto* parameter : f.processor.getParameters())
        parameterIds.insert (dynamic_cast<juce::RangedAudioParameter*> (parameter)->getParameterID());

    CHECK (f.editor->getKnobs().size() == 15);
    CHECK (f.editor->getDriveModeControl().getParameterId() == kicker::paramIds::driveMode);
    CHECK (controlIds == parameterIds);
}

TEST_CASE ("The Mode segments select Soft, Hard and Fold, and follow the parameter")
{
    EditorFixture f;
    auto& mode = f.editor->getDriveModeControl();
    auto* parameter = f.processor.state.getParameter (kicker::paramIds::driveMode);
    REQUIRE (mode.getNumSegments() == 3);
    CHECK (mode.getSelectedIndex() == 0);

    struct GestureLog : juce::AudioProcessorParameter::Listener
    {
        std::vector<juce::String> events;
        void parameterValueChanged (int, float) override { events.push_back ("value"); }
        void parameterGestureChanged (int, bool starting) override { events.push_back (starting ? "begin" : "end"); }
    } log;
    parameter->addListener (&log);
    mode.selectSegment (2);
    parameter->removeListener (&log);

    CHECK (f.processor.currentParams().driveMode == kicker::DriveMode::fold);
    CHECK (mode.getSelectedIndex() == 2);
    REQUIRE (log.events.size() >= 3);
    CHECK (log.events.front() == "begin");
    CHECK (log.events.back() == "end");

    // Out-of-range segments are ignored.
    mode.selectSegment (3);
    mode.selectSegment (-1);
    CHECK (f.processor.currentParams().driveMode == kicker::DriveMode::fold);

    // Host or preset changes move the highlight.
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (1.0f));
    CHECK (mode.getSelectedIndex() == 1);
    f.editor->handlePresetMenuResult (1); // Init
    CHECK (mode.getSelectedIndex() == static_cast<int> (f.processor.currentParams().driveMode));

    // Segments sit side by side inside the control.
    for (int i = 0; i < mode.getNumSegments(); ++i)
    {
        CHECK (mode.getLocalBounds().contains (mode.getSegmentBounds (i)));
        if (i > 0)
            CHECK (mode.getSegmentBounds (i - 1).getRight() < mode.getSegmentBounds (i).getX());
    }
}

TEST_CASE ("Knobs move their parameter and reset to its default")
{
    EditorFixture f;

    for (const auto& knob : f.editor->getKnobs())
    {
        auto* parameter = f.processor.state.getParameter (knob->getParameterId());
        CAPTURE (knob->getParameterId());

        const float target = parameter->convertFrom0to1 (0.75f);
        knob->getSlider().setValue (target, juce::sendNotificationSync);
        CHECK_THAT (f.processor.state.getRawParameterValue (knob->getParameterId())->load(),
                    WithinAbs (target, std::abs (target) * 1.0e-3 + 1.0e-3));
        CHECK (knob->getValueLabel().getText() == parameter->getCurrentValueAsText());

        const auto defaultValue = parameter->convertFrom0to1 (parameter->getDefaultValue());
        CHECK (knob->getSlider().isDoubleClickReturnEnabled());
        CHECK_THAT (knob->getSlider().getDoubleClickReturnValue(), WithinAbs (defaultValue, 1.0e-3));
    }
}

TEST_CASE ("Typing in a value label sets the parameter")
{
    EditorFixture f;

    for (const auto& knob : f.editor->getKnobs())
    {
        if (knob->getParameterId() != kicker::paramIds::tune)
            continue;

        knob->getValueLabel().setText ("70 Hz", juce::sendNotificationSync);
        CHECK_THAT (f.processor.state.getRawParameterValue (kicker::paramIds::tune)->load(), WithinAbs (70.0, 0.01));
        CHECK_THAT (knob->getSlider().getValue(), WithinAbs (70.0, 0.01));
    }
}

TEST_CASE ("Preset buttons and menu change the preset")
{
    EditorFixture f;
    auto& selector = f.editor->getPresetSelector();

    CHECK (selector.getDisplayedText() == "Init");

    f.editor->getNextButton().onClick();
    CHECK (f.processor.presets.currentIndex() == 1);
    CHECK (selector.getDisplayedText() == "808 Long");

    f.editor->getPreviousButton().onClick();
    f.editor->getPreviousButton().onClick();
    CHECK (f.processor.presets.currentIndex() == 6);
    CHECK (selector.getDisplayedText() == "Sub Boom");

    f.editor->handlePresetMenuResult (3); // menu item ids are list index + 1
    CHECK (f.processor.presets.currentName() == "909 Punch");
    CHECK_THAT (f.processor.state.getRawParameterValue (kicker::paramIds::tune)->load(), WithinAbs (57.0, 1.0e-3));
}

TEST_CASE ("Screen readers see the Mode segments as radio buttons they can press")
{
    EditorFixture f;
    auto& mode = f.editor->getDriveModeControl();

    // JUCE only builds accessibility handlers for components in a window.
    f.editor->addToDesktop (0);
    struct RemoveFromDesktop
    {
        juce::Component& c;
        ~RemoveFromDesktop() { c.removeFromDesktop(); }
    } removeLater { *f.editor };

    auto* group = mode.getAccessibilityHandler();
    REQUIRE (group != nullptr);
    CHECK (group->getRole() == juce::AccessibilityRole::group);
    CHECK (group->getTitle() == "Mode");

    const juce::StringArray names { "Soft", "Hard", "Fold" };
    for (int i = 0; i < mode.getNumSegments(); ++i)
    {
        auto& segment = mode.getSegment (i);
        CAPTURE (i);
        CHECK_FALSE (segment.getWantsKeyboardFocus()); // keys stay with the host
        auto* handler = segment.getAccessibilityHandler();
        REQUIRE (handler != nullptr);
        CHECK (handler->getRole() == juce::AccessibilityRole::radioButton);
        CHECK (handler->getTitle() == names[i]);
        CHECK (handler->getCurrentState().isCheckable());
        CHECK (handler->getCurrentState().isChecked() == (i == mode.getSelectedIndex()));
    }

    // Press "Fold": the parameter follows, and only Fold reads as checked. A press clicks asynchronously.
    REQUIRE (mode.getSegment (2).getAccessibilityHandler()->getActions().invoke (juce::AccessibilityActionType::press));
    CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.05, false); // deliver JUCE's queued messages (macOS)
    CHECK (f.processor.currentParams().driveMode == kicker::DriveMode::fold);
    for (int i = 0; i < mode.getNumSegments(); ++i)
        CHECK (mode.getSegment (i).getAccessibilityHandler()->getCurrentState().isChecked() == (i == 2));

    // Toggling the selected segment off can't leave no mode selected.
    REQUIRE (mode.getSegment (2).getAccessibilityHandler()->getActions().invoke (juce::AccessibilityActionType::toggle));
    CHECK (f.processor.currentParams().driveMode == kicker::DriveMode::fold);
    CHECK (mode.getSegment (2).getToggleState());

    // Toggling another one on selects it.
    REQUIRE (mode.getSegment (0).getAccessibilityHandler()->getActions().invoke (juce::AccessibilityActionType::toggle));
    CHECK (f.processor.currentParams().driveMode == kicker::DriveMode::soft);
    CHECK (mode.getSegment (0).getToggleState());
    CHECK_FALSE (mode.getSegment (2).getToggleState());
}

TEST_CASE ("The MIDI-in light shows host notes only; Play and the playhead show every hit")
{
    EditorFixture f;
    f.processor.prepareToPlay (48000.0, 256);
    auto& bar = f.editor->getPlayPad();
    juce::AudioBuffer<float> buffer (2, 256);

    // Clicking Play with no MIDI: the play button and playhead light, the MIDI light stays off.
    juce::MidiBuffer noMidi;
    bar.onPlay();
    f.processor.processBlock (buffer, noMidi);
    CHECK (f.processor.getHitCount() == 1);
    CHECK (f.processor.getMidiNoteCount() == 0);
    f.editor->syncWithProcessor();
    CHECK (bar.isPlayLit());
    CHECK_FALSE (bar.isMidiLit());

    // A note from the host lights both.
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 36, 0.8f), 10);
    midi.addEvent (juce::MidiMessage::noteOff (1, 36), 100);
    f.processor.processBlock (buffer, midi);
    CHECK (f.processor.getHitCount() == 2);
    CHECK (f.processor.getMidiNoteCount() == 1);
    f.editor->syncWithProcessor();
    CHECK (bar.isMidiLit());
    CHECK (bar.isPlayLit());
}

TEST_CASE ("Cards follow the signal: Pitch > Body > Amp Env + Click > Drive > Output")
{
    EditorFixture f;
    const auto& cards = f.editor->getCards();
    const auto& glyphs = f.editor->getGlyphs();
    REQUIRE (cards.size() == 6);
    REQUIRE (glyphs.size() == 5);

    const std::vector<juce::String> titles { "Pitch", "Body", "Amp Env", "Click", "Drive", "Output" };
    const std::vector<std::vector<juce::String>> rows {
        { kicker::paramIds::sweep, kicker::paramIds::sweepTime },
        { kicker::paramIds::tune, kicker::paramIds::shape },
        { kicker::paramIds::hold, kicker::paramIds::decay, kicker::paramIds::tailLevel, kicker::paramIds::tailDecay },
        { kicker::paramIds::clickLevel, kicker::paramIds::clickTone, kicker::paramIds::clickLength },
        { kicker::paramIds::drive, kicker::paramIds::driveMode },
        { kicker::paramIds::tone, kicker::paramIds::level, kicker::paramIds::velSens },
    };

    for (size_t i = 0; i < cards.size(); ++i)
    {
        CAPTURE (i);
        CHECK (cards[i]->getCardTitle() == titles[i]);
        REQUIRE (cards[i]->getRows().size() == rows[i].size());
        for (size_t r = 0; r < rows[i].size(); ++r)
        {
            auto* row = cards[i]->getRows()[r];
            juce::String id;
            if (auto* knob = dynamic_cast<suite::KnobRow*> (row))
                id = knob->getParameterId();
            else if (auto* segments = dynamic_cast<suite::SegmentedControl*> (row))
                id = segments->getParameterId();
            CHECK (id == rows[i][r]);
        }

        // Every card is the same size, on one line, with a glyph filling each gap.
        CHECK (cards[i]->getBounds() == cards[0]->getBounds().withX (cards[i]->getX()));
        if (i > 0)
        {
            const auto& glyph = glyphs[i - 1];
            CHECK (glyph->getX() == cards[i - 1]->getRight());
            CHECK (glyph->getRight() == cards[i]->getX());
            const auto expected = i == 3 ? suite::FlowGlyph::Kind::plus : suite::FlowGlyph::Kind::chevron;
            CHECK (glyph->getKind() == expected);
        }
    }

    // The cards and the Play bar span the display card exactly.
    CHECK (cards.front()->getX() == f.editor->getDisplayBounds().getX());
    CHECK (cards.back()->getRight() == f.editor->getDisplayBounds().getRight());
    CHECK (f.editor->getPlayPad().getX() == f.editor->getDisplayBounds().getX());
    CHECK (f.editor->getPlayPad().getRight() == f.editor->getDisplayBounds().getRight());
}

TEST_CASE ("Every control fits inside its card and the window without overlapping anything")
{
    EditorFixture f;
    auto& editor = *f.editor;

    std::vector<juce::Component*> controls;
    for (const auto& knob : editor.getKnobs())
        controls.push_back (knob.get());
    controls.push_back (&editor.getDriveModeControl());

    const auto inEditor = [&editor] (juce::Component* c) { return editor.getLocalArea (c, c->getLocalBounds()); };
    const std::vector<juce::Rectangle<int>> topLevel { editor.getHeader().getBounds(), editor.getDisplayBounds(),
                                                       editor.getPlayPad().getBounds() };

    for (const auto& area : topLevel)
        CHECK (editor.getLocalBounds().contains (area));
    for (size_t a = 0; a < topLevel.size(); ++a)
        for (size_t b = a + 1; b < topLevel.size(); ++b)
            CHECK_FALSE (topLevel[a].intersects (topLevel[b]));

    for (const auto& card : editor.getCards())
        for (const auto& area : topLevel)
            CHECK_FALSE (card->getBounds().intersects (area));

    for (size_t i = 0; i < controls.size(); ++i)
    {
        CAPTURE (controls[i]->getTitle(), i);
        auto* card = controls[i]->getParentComponent();
        REQUIRE (card != nullptr);
        CHECK (card->getLocalBounds().reduced (1).contains (controls[i]->getBounds()));
        for (size_t j = i + 1; j < controls.size(); ++j)
            CHECK_FALSE (inEditor (controls[i]).intersects (inEditor (controls[j])));
    }

    // Name and value fit beside every knob.
    for (const auto& knob : editor.getKnobs())
    {
        CAPTURE (knob->getParameterId());
        CHECK (knob->getValueLabel().getWidth() >= 56);
        const auto name = knob->getNameLabel().getText();
        CHECK (suite::textWidth (knob->getNameLabel().getFont(), name) <= static_cast<float> (knob->getNameLabel().getWidth()));
        CHECK (knob->getLocalBounds().contains (knob->getValueLabel().getBounds()));
    }
}

TEST_CASE ("Clicking the preset name opens the preset menu; the arrows don't")
{
    EditorFixture f;
    auto& pill = f.editor->getPresetSelector();
    juce::PopupMenu::dismissAllActiveMenus();

    int nameClicks = 0;
    const auto open = pill.onNameClicked;
    pill.onNameClicked = [&] { ++nameClicks; open(); };

    auto source = juce::Desktop::getInstance().getMainMouseSource();
    const auto clickAt = [&] (juce::Point<int> position)
    {
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent event (source, position.toFloat(), {}, juce::MouseInputSource::defaultPressure,
                                      0.0f, 0.0f, 0.0f, 0.0f, &pill, &pill, now, position.toFloat(), now, 1, false);
        pill.mouseDown (event);
    };

    clickAt (pill.getPreviousButton().getBounds().getCentre());
    clickAt (pill.getNextButton().getBounds().getCentre());
    CHECK (nameClicks == 0);

    clickAt (pill.getNameArea().getCentre());
    CHECK (nameClicks == 1);
    CHECK (juce::PopupMenu::dismissAllActiveMenus());
}

TEST_CASE ("Preset pill badges factory presets FACTORY and user presets USER")
{
    EditorFixture f;
    auto& pill = f.editor->getPresetSelector();
    CHECK (pill.getBadgeText() == "FACTORY");

    f.editor->finishSaveAs ("Mine");
    CHECK (f.processor.presets.currentIsUser());
    CHECK (pill.getDisplayedText() == "Mine");
    CHECK (pill.getBadgeText() == "USER");

    f.editor->getNextButton().onClick(); // wraps round to the first factory preset
    CHECK (pill.getBadgeText() == "FACTORY");
}

TEST_CASE ("Waveform labels describe the pitch sweep, the click and the shown length")
{
    EditorFixture f;
    auto& display = f.editor->getWaveformDisplay();
    const auto set = [&f] (const char* id, float value)
    {
        auto* parameter = f.processor.state.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    set (kicker::paramIds::sweep, 36.0f);
    set (kicker::paramIds::sweepTime, 25.0f);
    set (kicker::paramIds::clickLength, 8.0f);
    set (kicker::paramIds::tailLevel, 0.0f);
    display.refreshNow();
    CHECK (display.pitchText() == juce::String::fromUTF8 ("pitch +36 st \xc2\xb7 \xcf\x84 25 ms"));
    CHECK (display.clickText() == "click 8 ms");
    CHECK (display.lengthText() == "600 ms");

    set (kicker::paramIds::sweep, 4.5f);
    set (kicker::paramIds::sweepTime, 7.5f);
    set (kicker::paramIds::clickLength, 12.4f);
    set (kicker::paramIds::tailLevel, 20.0f);
    set (kicker::paramIds::tailDecay, 2000.0f);
    display.refreshNow();
    CHECK (display.pitchText() == juce::String::fromUTF8 ("pitch +4.5 st \xc2\xb7 \xcf\x84 7.5 ms"));
    CHECK (display.clickText() == "click 12 ms");
    CHECK (display.lengthText() == juce::String (display.getLengthSeconds(), 1) + " s");
    CHECK (display.getLengthSeconds() > 1.0);

    set (kicker::paramIds::sweep, 0.0f);
    display.refreshNow();
    CHECK (display.pitchText() == "pitch flat");
}

TEST_CASE ("suite_ui knows nothing about Kicker")
{
    // The module must work unchanged in other plug-ins: no Kicker headers, names or parameter IDs.
    const juce::File module (juce::String (KICKER_SOURCE_DIR) + "/modules/suite_ui");
    REQUIRE (module.isDirectory());

    const auto files = module.findChildFiles (juce::File::findFiles, true, "*.h;*.cpp;*.txt");
    REQUIRE (files.size() > 10);

    juce::StringArray forbidden { "kicker", "paramIds", "PluginProcessor", "Parameters.h", "KickParams", "BinaryData.h" };
    for (const auto& id : { kicker::paramIds::tune, kicker::paramIds::sweepTime, kicker::paramIds::clickLevel,
                            kicker::paramIds::driveMode, kicker::paramIds::tailDecay, kicker::paramIds::velSens })
        forbidden.add ("\"" + juce::String (id) + "\"");

    for (const auto& file : files)
    {
        if (file.getFileName().endsWith ("-OFL.txt"))
            continue;
        const auto text = file.loadFileAsString();
        for (const auto& word : forbidden)
        {
            CAPTURE (file.getFullPathName(), word);
            CHECK_FALSE (text.containsIgnoreCase (word));
        }
    }
}

TEST_CASE ("Waveform display renders 600 ms of the current kick")
{
    EditorFixture f;
    auto& display = f.editor->getWaveformDisplay();

    const auto& wave = display.getWaveform();
    CHECK (wave.size() == static_cast<size_t> (kicker::ui::WaveformDisplay::renderSampleRate * 0.6));

    float peak = 0.0f;
    for (const float v : wave)
        peak = std::max (peak, std::abs (v));
    CHECK (peak > 0.5f);
    CHECK (peak < 1.0f);

    // A quieter Level shows up after a refresh.
    f.processor.state.getParameter (kicker::paramIds::level)->setValueNotifyingHost (0.0f); // -24 dB
    display.refreshNow();
    float quietPeak = 0.0f;
    for (const float v : display.getWaveform())
        quietPeak = std::max (quietPeak, std::abs (v));
    CHECK_THAT (20.0 * std::log10 (quietPeak / peak), WithinAbs (-24.0, 0.5));
}

TEST_CASE ("Waveform shows 600 ms with the tail off and stretches to fit a tail")
{
    EditorFixture f;
    auto& display = f.editor->getWaveformDisplay();
    const double sr = kicker::ui::WaveformDisplay::renderSampleRate;
    CHECK_THAT (display.getLengthSeconds(), WithinAbs (0.6, 1.0e-9));

    auto set = [&f] (const char* id, float plain)
    {
        auto* parameter = f.processor.state.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (plain));
    };
    set (kicker::paramIds::tailLevel, 10.0f);   // -20 dB, reached 93 ms into the 280 ms Decay
    set (kicker::paramIds::tailDecay, 1500.0f); // then 40 dB more over 1000 ms
    const auto preparesBefore = f.editor->getSpectrumDisplay().getPrepareCount();
    display.refreshNow();

    CHECK_THAT (display.getLengthSeconds(), WithinAbs (1.1, 1.0e-9));
    CHECK (display.getWaveform().size() == static_cast<size_t> (sr * 1.1));
    CHECK (f.editor->getSpectrumDisplay().getPrepareCount() > preparesBefore);

    // The tail is still audible at 600 ms, where the plain kick has long gone.
    const auto& wave = display.getWaveform();
    float late = 0.0f;
    for (auto i = static_cast<size_t> (0.6 * sr); i < static_cast<size_t> (0.65 * sr); ++i)
        late = std::max (late, std::abs (wave[i]));
    CHECK (late > 0.01f);

    // The longest possible kick (200 ms Hold, all tail over 3 s) fits within the cap.
    set (kicker::paramIds::tailLevel, 100.0f);
    set (kicker::paramIds::tailDecay, 3000.0f);
    set (kicker::paramIds::hold, 200.0f);
    display.refreshNow();
    CHECK (display.getLengthSeconds() <= kicker::ui::WaveformDisplay::maxLengthSeconds);
    CHECK_THAT (display.getLengthSeconds(), WithinAbs (3.2, 1.0e-9));
}

TEST_CASE ("Spectrum display follows a tail that starts after the first 683 ms")
{
    EditorFixture f;
    auto set = [&f] (const char* id, float plain)
    {
        auto* parameter = f.processor.state.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (plain));
    };
    set (kicker::paramIds::decay, 1500.0f);
    set (kicker::paramIds::tailLevel, 1.0f);
    set (kicker::paramIds::tailDecay, 1500.0f);
    f.editor->getWaveformDisplay().refreshNow();
    const auto before = f.editor->getSpectrumDisplay().getSpectrum().magnitudes;

    set (kicker::paramIds::tailDecay, 3000.0f);
    f.editor->getWaveformDisplay().refreshNow();
    const auto& after = f.editor->getSpectrumDisplay().getSpectrum().magnitudes;
    CHECK (after != before);
}

TEST_CASE ("Waveform and spectrum redraw when Hold changes")
{
    EditorFixture f;
    auto& display = f.editor->getWaveformDisplay();
    const auto before = display.getWaveform();
    const auto preparesBefore = f.editor->getSpectrumDisplay().getPrepareCount();

    auto* hold = f.processor.state.getParameter (kicker::paramIds::hold);
    hold->setValueNotifyingHost (hold->convertTo0to1 (100.0f));
    display.refreshNow();

    const auto& after = display.getWaveform();
    REQUIRE (after.size() == before.size());
    // At 150 ms the held kick is still near full level; the default one is ~20 dB down (after drive).
    const auto at150 = static_cast<size_t> (0.15 * kicker::ui::WaveformDisplay::renderSampleRate);
    const auto window = static_cast<size_t> (0.02 * kicker::ui::WaveformDisplay::renderSampleRate);
    float peakBefore = 0.0f, peakAfter = 0.0f;
    for (size_t i = at150; i < at150 + window; ++i)
    {
        peakBefore = std::max (peakBefore, std::abs (before[i]));
        peakAfter = std::max (peakAfter, std::abs (after[i]));
    }
    CHECK (peakAfter > 5.0f * peakBefore);
    CHECK (f.editor->getSpectrumDisplay().getPrepareCount() > preparesBefore);
}

TEST_CASE ("Play pad auditions a full-velocity kick")
{
    EditorFixture f;
    f.processor.prepareToPlay (48000.0, 256);

    const auto hitsBefore = f.processor.getHitCount();
    f.editor->getPlayPad().onPlay();

    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    f.processor.processBlock (buffer, midi);

    CHECK (f.processor.getHitCount() == hitsBefore + 1);
    CHECK (buffer.getMagnitude (0, 0, 256) > 0.1f);

    // The request is consumed: the next block doesn't retrigger.
    f.processor.processBlock (buffer, midi);
    CHECK (f.processor.getHitCount() == hitsBefore + 1);
}

// Run explicitly: KickerTests "[snapshot]"
TEST_CASE ("Write editor snapshots", "[.snapshot]")
{
    EditorFixture f;
    const auto write = [&f] (const char* path)
    {
        f.editor->getWaveformDisplay().refreshNow();
        const auto image = f.editor->createComponentSnapshot (f.editor->getLocalBounds(), true, 2.0f);
        const juce::File file (path);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        REQUIRE (stream.openedOk());
        juce::PNGImageFormat png;
        REQUIRE (png.writeImageToStream (image, stream));
    };

    f.editor->handlePresetMenuResult (4); // Techno Rumble
    write ("/tmp/kicker_ui.png");

    // Sub Boom with a long sub tail.
    f.editor->handlePresetMenuResult (7);
    const auto set = [&f] (const char* id, float value)
    {
        auto* parameter = f.processor.state.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };
    set (kicker::paramIds::hold, 40.0f);
    set (kicker::paramIds::tailLevel, 25.0f);
    set (kicker::paramIds::tailDecay, 900.0f);
    write ("/tmp/kicker_ui_tail.png");
}

TEST_CASE ("Value fields fit their longest text")
{
    EditorFixture f;

    for (const auto& knob : f.editor->getKnobs())
    {
        auto* parameter = f.processor.state.getParameter (knob->getParameterId());
        auto& label = knob->getValueLabel();

        for (const float normalised : { 0.0f, 0.5f, 1.0f, parameter->getDefaultValue() })
        {
            const auto text = parameter->getText (normalised, 32);
            const float textWidth = juce::GlyphArrangement::getStringWidth (label.getFont(), text);
            CAPTURE (knob->getParameterId(), text, textWidth, label.getWidth());
            CHECK (textWidth <= static_cast<float> (label.getWidth() - 2)); // left-aligned, with room to spare
        }
    }
}

TEST_CASE ("Plug-in view accepts keyboard focus so value fields can be typed into")
{
    // EDITOR_WANTS_KEYBOARD_FOCUS in CMake; without it the macOS VST3 view refuses first responder.
    STATIC_REQUIRE (JucePlugin_EditorRequiresKeyboardFocus == 1);

    EditorFixture f;
    CHECK_FALSE (f.editor->getWantsKeyboardFocus());
    CHECK_FALSE (f.editor->getNextButton().getWantsKeyboardFocus());
    CHECK_FALSE (f.editor->getPreviousButton().getWantsKeyboardFocus());
    CHECK_FALSE (f.editor->getPresetSelector().getWantsKeyboardFocus());
    for (const auto& knob : f.editor->getKnobs())
        CHECK_FALSE (knob->getSlider().getWantsKeyboardFocus());
}

TEST_CASE ("Typed values are sent inside a complete edit gesture")
{
    EditorFixture f;

    struct GestureLog : juce::AudioProcessorParameter::Listener
    {
        std::vector<juce::String> events;
        void parameterValueChanged (int, float) override { events.push_back ("value"); }
        void parameterGestureChanged (int, bool starting) override { events.push_back (starting ? "begin" : "end"); }
    } log;

    auto* tune = f.processor.state.getParameter (kicker::paramIds::tune);
    tune->addListener (&log);

    for (const auto& knob : f.editor->getKnobs())
        if (knob->getParameterId() == kicker::paramIds::tune)
            knob->getValueLabel().setText ("70 Hz", juce::sendNotificationSync);

    tune->removeListener (&log);

    REQUIRE (log.events.size() >= 3);
    CHECK (log.events.front() == "begin");
    CHECK (log.events.back() == "end");
    CHECK (std::find (log.events.begin(), log.events.end(), "value") != log.events.end());
}

TEST_CASE ("Editor preset changes tell the host the program changed")
{
    EditorFixture f;

    struct ProgramLog : juce::AudioProcessorListener
    {
        int programChanges = 0;
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
        {
            if (details.programChanged)
                ++programChanges;
        }
    } log;

    f.processor.addListener (&log);

    f.editor->getNextButton().onClick();
    CHECK (log.programChanges == 1);
    CHECK (f.processor.getCurrentProgram() == 1);

    f.editor->getPreviousButton().onClick();
    CHECK (log.programChanges == 2);
    CHECK (f.processor.getCurrentProgram() == 0);

    f.editor->handlePresetMenuResult (6);
    CHECK (log.programChanges == 3);
    CHECK (f.processor.getCurrentProgram() == 5);

    f.processor.removeListener (&log);
}

TEST_CASE ("Waveform keeps updating during a continuous parameter ramp")
{
    EditorFixture f;
    auto& display = f.editor->getWaveformDisplay();
    auto* decay = f.processor.state.getParameter (kicker::paramIds::decay);

    // A 500 ms ramp with a new value every 10 ms, much faster than the render interval.
    const double start = juce::Time::getMillisecondCounterHiRes() + 1000.0;
    const int rendersBefore = display.getRenderCount();
    for (int step = 0; step <= 50; ++step)
    {
        decay->setValueNotifyingHost (static_cast<float> (step) / 50.0f);
        display.update (start + step * 10.0);
    }
    const int rendersDuringRamp = display.getRenderCount() - rendersBefore;
    CHECK (rendersDuringRamp >= 8);  // ~every 50 ms, not just once at the end
    CHECK (rendersDuringRamp <= 12); // but bounded

    // Once the ramp stops, one more update shows the final value.
    display.update (start + 600.0);
    const int afterStop = display.getRenderCount();
    display.update (start + 700.0);
    CHECK (display.getRenderCount() == afterStop); // nothing left to redraw
}

TEST_CASE ("Wordmark typeface is embedded and loads")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const auto typeface = kicker::ui::wordmarkTypeface();
    REQUIRE (typeface != nullptr);
    CHECK (typeface->getName().contains ("Racing Sans"));
    CHECK (kicker::ui::wordmarkFont().getTypefacePtr() == typeface);
}
