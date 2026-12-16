#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <set>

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
    CHECK (f.editor->getWidth() == 760);
    CHECK (f.editor->getHeight() == 584);
    f.editor.reset();
    CHECK (f.processor.getActiveEditor() == nullptr);
}

TEST_CASE ("Every parameter has exactly one knob attached to it")
{
    EditorFixture f;

    std::set<juce::String> knobIds;
    for (const auto& knob : f.editor->getKnobs())
        knobIds.insert (knob->getParameterId());

    std::set<juce::String> parameterIds;
    for (auto* parameter : f.processor.getParameters())
        parameterIds.insert (dynamic_cast<juce::RangedAudioParameter*> (parameter)->getParameterID());

    CHECK (f.editor->getKnobs().size() == 16);
    CHECK (knobIds == parameterIds);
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

TEST_CASE ("Envelope knobs run Hold, Decay, Tail, Tail Decay, and every knob fits without overlapping")
{
    EditorFixture f;
    const auto& knobs = f.editor->getKnobs();

    const auto find = [&knobs] (const char* id) -> const kicker::ui::Knob*
    {
        for (const auto& knob : knobs)
            if (knob->getParameterId() == id)
                return knob.get();
        return nullptr;
    };
    const auto* hold = find (kicker::paramIds::hold);
    const auto* decay = find (kicker::paramIds::decay);
    REQUIRE (hold != nullptr);
    REQUIRE (decay != nullptr);
    const auto* tail = find (kicker::paramIds::tailLevel);
    const auto* tailDecay = find (kicker::paramIds::tailDecay);
    REQUIRE (tail != nullptr);
    REQUIRE (tailDecay != nullptr);
    CHECK (hold->getY() == decay->getY());
    CHECK (hold->getRight() == decay->getX());
    CHECK (decay->getRight() == tail->getX());
    CHECK (tail->getRight() == tailDecay->getX());
    CHECK (tailDecay->getY() == decay->getY());
    CHECK (f.editor->getLocalBounds().contains (f.editor->getPlayPad().getBounds()));

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        CAPTURE (knobs[i]->getParameterId());
        CHECK (f.editor->getLocalBounds().contains (knobs[i]->getBounds()));
        CHECK (knobs[i]->getValueLabel().getWidth() >= 52);
        CHECK_FALSE (knobs[i]->getBounds().intersects (f.editor->getPlayPad().getBounds()));
        for (size_t j = i + 1; j < knobs.size(); ++j)
            CHECK_FALSE (knobs[i]->getBounds().intersects (knobs[j]->getBounds()));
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
TEST_CASE ("Write an editor snapshot", "[.snapshot]")
{
    EditorFixture f;
    const auto image = f.editor->createComponentSnapshot (f.editor->getLocalBounds(), true, 2.0f);
    const juce::File file ("/tmp/kicker_ui.png");
    file.deleteFile();
    juce::FileOutputStream stream (file);
    REQUIRE (stream.openedOk());
    juce::PNGImageFormat png;
    REQUIRE (png.writeImageToStream (image, stream));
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
            CHECK (textWidth <= static_cast<float> (label.getWidth() - 8)); // at least 4 px padding each side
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
