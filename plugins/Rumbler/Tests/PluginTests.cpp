#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <set>

#include "PluginEditor.h"
#include "PluginProcessor.h"

using Catch::Matchers::WithinAbs;

namespace
{
std::multiset<juce::String> parameterIds (juce::AudioProcessor& processor)
{
    std::multiset<juce::String> ids;
    for (auto* parameter : processor.getParameters())
        ids.insert (dynamic_cast<juce::RangedAudioParameter*> (parameter)->getParameterID());
    return ids;
}

juce::AudioBuffer<float> play (RumblerAudioProcessor& processor, juce::MidiBuffer midi, int numSamples = 4800)
{
    juce::AudioBuffer<float> buffer (2, numSamples);
    processor.processBlock (buffer, midi);
    return buffer;
}
}

TEST_CASE ("Every spec control is a host parameter with a unique ID")
{
    RumblerAudioProcessor processor;
    const auto ids = parameterIds (processor);
    CHECK (ids.size() == 58);
    CHECK (std::set<juce::String> (ids.begin(), ids.end()).size() == ids.size());
}

TEST_CASE ("Parameter defaults read back as the engine's defaults")
{
    RumblerAudioProcessor processor;
    const rumbler::RumblerParams defaults;
    const auto p = rumbler::ParameterReader (processor.state).read();

    CHECK (p.squelch.wave == defaults.squelch.wave);
    CHECK_THAT (p.squelch.cutoffHz, WithinAbs (defaults.squelch.cutoffHz, 0.5));
    CHECK_THAT (p.squelch.resonance, WithinAbs (defaults.squelch.resonance, 1e-4));
    CHECK_THAT (p.body.envAmount, WithinAbs (defaults.body.envAmount, 1e-4));
    CHECK (p.body.osc2 == defaults.body.osc2);
    CHECK (p.body.filterMode == defaults.body.filterMode);
    CHECK_THAT (p.body.ampEnv.sustain, WithinAbs (defaults.body.ampEnv.sustain, 1e-4));
    CHECK (p.sub.octave == defaults.sub.octave);
    CHECK (p.sub.lowCut == defaults.sub.lowCut);
    CHECK (p.voice.accentThreshold == 100);
    CHECK (juce::exactlyEqual (p.voice.bendRangeSemitones, 2.0f));
    CHECK (p.voice.glideMode == rumbler::GlideMode::legato);
    CHECK_FALSE (p.squelch.mute);
}

TEST_CASE ("Parameter text: levels show -inf at the bottom, and typed values read back")
{
    RumblerAudioProcessor processor;
    auto* level = processor.state.getParameter (rumbler::paramIds::sqLevel);
    CHECK (level->getText (0.0f, 32) == "-inf dB");
    CHECK (level->getText (1.0f, 32) == "6.0 dB");
    CHECK (juce::exactlyEqual (level->convertFrom0to1 (level->getValueForText ("-inf")), rumbler::minLevelDb));

    auto* decay = processor.state.getParameter (rumbler::paramIds::sqDecay);
    CHECK_THAT (decay->convertFrom0to1 (decay->getValueForText ("1.5 s")), WithinAbs (1500.0, 0.5));
    CHECK_THAT (decay->convertFrom0to1 (decay->getValueForText ("250 ms")), WithinAbs (250.0, 0.5));

    auto* cutoff = processor.state.getParameter (rumbler::paramIds::bdCutoff);
    CHECK_THAT (cutoff->convertFrom0to1 (cutoff->getValueForText ("2.5 kHz")), WithinAbs (2500.0, 1.0));
}

TEST_CASE ("State saves and restores every parameter")
{
    RumblerAudioProcessor source;
    source.state.getParameter (rumbler::paramIds::sqCutoff)->setValueNotifyingHost (0.8f);
    source.state.getParameter (rumbler::paramIds::bdFilterType)->setValueNotifyingHost (1.0f);
    source.state.getParameter (rumbler::paramIds::subMute)->setValueNotifyingHost (1.0f);
    source.state.getParameter (rumbler::paramIds::glideMode)->setValueNotifyingHost (1.0f);

    juce::MemoryBlock saved;
    source.getStateInformation (saved);

    RumblerAudioProcessor restored;
    restored.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));

    for (auto* parameter : source.getParameters())
    {
        const auto id = dynamic_cast<juce::RangedAudioParameter*> (parameter)->getParameterID();
        CAPTURE (id);
        CHECK_THAT (restored.state.getParameter (id)->getValue(), WithinAbs (parameter->getValue(), 1e-6));
    }
}

TEST_CASE ("State from another plug-in is ignored")
{
    RumblerAudioProcessor processor;
    const auto before = processor.state.getParameter (rumbler::paramIds::sqCutoff)->getValue();
    juce::MemoryBlock foreign;
    juce::AudioProcessor::copyXmlToBinary (juce::XmlElement ("KickerState"), foreign);
    processor.setStateInformation (foreign.getData(), static_cast<int> (foreign.getSize()));
    CHECK (juce::exactlyEqual (processor.state.getParameter (rumbler::paramIds::sqCutoff)->getValue(), before));
}

TEST_CASE ("The processor plays MIDI notes on their sample, the same on both channels")
{
    RumblerAudioProcessor processor;
    processor.prepareToPlay (48000.0, 4800);

    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 36, static_cast<juce::uint8> (100)), 1000);
    const auto buffer = play (processor, midi);

    for (int i = 0; i < 1000; ++i)
        REQUIRE (juce::exactlyEqual (buffer.getSample (0, i), 0.0f));
    CHECK (buffer.getMagnitude (0, 1000, 3800) > 0.01f);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
        REQUIRE (juce::exactlyEqual (buffer.getSample (0, i), buffer.getSample (1, i)));

    // A note-on with velocity 0 is a note-off.
    juce::MidiBuffer off;
    off.addEvent (juce::MidiMessage::noteOn (1, 36, static_cast<juce::uint8> (0)), 0);
    play (processor, off);
    for (int i = 0; i < 20; ++i)
        play (processor, {});
    CHECK (juce::exactlyEqual (play (processor, {}).getMagnitude (0, 0, 4800), 0.0f));
}

TEST_CASE ("Only a stereo output with no input is supported")
{
    RumblerAudioProcessor processor;
    juce::AudioProcessor::BusesLayout stereo;
    stereo.outputBuses.add (juce::AudioChannelSet::stereo());
    CHECK (processor.checkBusesLayoutSupported (stereo));

    juce::AudioProcessor::BusesLayout mono;
    mono.outputBuses.add (juce::AudioChannelSet::mono());
    CHECK_FALSE (processor.checkBusesLayoutSupported (mono));
}

TEST_CASE ("Editor builds at 910 x 806 with exactly one control for every parameter")
{
    juce::ScopedJuceInitialiser_GUI gui;
    RumblerAudioProcessor processor;
    std::unique_ptr<RumblerAudioProcessorEditor> editor (dynamic_cast<RumblerAudioProcessorEditor*> (processor.createEditor()));
    REQUIRE (editor != nullptr);
    CHECK (editor->getWidth() == 910);
    CHECK (editor->getHeight() == 806);

    // The main screen and the two settings panels hold one control per parameter between them.
    std::multiset<juce::String> controlIds;
    for (const auto& knob : editor->getKnobs())
        controlIds.insert (knob->getParameterId());
    for (const auto& segments : editor->getSegments())
        controlIds.insert (segments->getParameterId());
    for (const auto& envelope : editor->getEnvelopes())
        for (int i = 0; i < 4; ++i)
            controlIds.insert (envelope->getParameterId (i));
    for (const auto& level : editor->getLevels())
        controlIds.insert (level->getParameterId());
    CHECK (editor->getMuteButtons().size() == 3);
    for (const auto* id : { rumbler::paramIds::sqMute, rumbler::paramIds::bdMute, rumbler::paramIds::subMute })
        controlIds.insert (id);
    for (const auto& panel : { editor->createMorePanel(), editor->createVoicePanel() })
    {
        for (auto* child : panel->getChildren())
        {
            if (auto* knob = dynamic_cast<suite::KnobRow*> (child))
                controlIds.insert (knob->getParameterId());
            else if (auto* segments = dynamic_cast<suite::SegmentedControl*> (child))
                controlIds.insert (segments->getParameterId());
            CHECK (panel->getLocalBounds().contains (child->getBounds()));
        }
    }

    CHECK (controlIds == parameterIds (processor));

    // Lanes and cards fit inside the window, and controls stay inside them.
    std::vector<juce::Component*> sections;
    for (const auto& lane : editor->getLanes())
        sections.push_back (lane.get());
    for (const auto& card : editor->getCards())
        sections.push_back (card.get());
    CHECK (sections.size() == 5);
    for (auto* section : sections)
    {
        CHECK (editor->getLocalBounds().contains (section->getBounds()));
        for (auto* child : section->getChildren())
            CHECK (section->getLocalBounds().contains (child->getBounds()));
    }
    // Nothing on the main screen overlaps: lanes, cards and the display are apart.
    for (size_t i = 0; i < sections.size(); ++i)
    {
        CHECK_FALSE (sections[i]->getBounds().intersects (editor->getDisplay().getBounds()));
        for (size_t j = i + 1; j < sections.size(); ++j)
            CHECK_FALSE (sections[i]->getBounds().intersects (sections[j]->getBounds()));
    }

    editor.reset();
    CHECK (processor.getActiveEditor() == nullptr);
}

TEST_CASE ("The Mute buttons follow their parameters")
{
    juce::ScopedJuceInitialiser_GUI gui;
    RumblerAudioProcessor processor;
    std::unique_ptr<RumblerAudioProcessorEditor> editor (dynamic_cast<RumblerAudioProcessorEditor*> (processor.createEditor()));
    auto& button = *editor->getMuteButtons()[0];
    CHECK_FALSE (button.getToggleState());
    button.setToggleState (true, juce::sendNotificationSync);
    CHECK (juce::exactlyEqual (processor.state.getRawParameterValue (rumbler::paramIds::sqMute)->load(), 1.0f));

    processor.state.getParameter (rumbler::paramIds::sqMute)->setValueNotifyingHost (0.0f);
    CHECK_FALSE (button.getToggleState());
}

// Run explicitly: RumblerTests "[snapshot]". Writes the editor to $RUMBLER_SNAPSHOT, or /tmp/rumbler_ui.png.
TEST_CASE ("Write editor snapshot", "[.snapshot]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    RumblerAudioProcessor processor;
    // Hold an accented note so the scope, spectrum and activity box have something to show.
    processor.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 45, static_cast<juce::uint8> (120)), 0);
    for (int block = 0; block < 12; ++block)
    {
        processor.processBlock (buffer, midi);
        midi.clear();
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    auto& rumblerEditor = dynamic_cast<RumblerAudioProcessorEditor&> (*editor);
    rumblerEditor.getDisplay().refresh();
    rumblerEditor.getActivityBox().refresh();
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);

    const auto path = juce::SystemStats::getEnvironmentVariable ("RUMBLER_SNAPSHOT", "/tmp/rumbler_ui.png");
    const juce::File file (path);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    REQUIRE (stream.openedOk());
    juce::PNGImageFormat png;
    REQUIRE (png.writeImageToStream (image, stream));
}

TEST_CASE ("The reported tail covers the longest release all the way to silence")
{
    RumblerAudioProcessor processor;
    const double tail = processor.getTailLengthSeconds();

    // Measure a held note at the longest Sub and Body releases.
    rumbler::RumblerParams p;
    p.body.ampEnv.releaseMs = 5000.0f;
    p.sub.env.releaseMs = 5000.0f;
    rumbler::RumblerEngine engine;
    engine.setParams (p);
    engine.prepare (48000.0);
    engine.noteOn (36, 100);
    std::vector<float> block (480);
    for (int i = 0; i < 100; ++i)
        engine.render (block.data(), 480);
    engine.noteOff (36);

    int samples = 0;
    while (engine.isActive())
    {
        engine.render (block.data(), 480);
        samples += 480;
    }
    const double measured = samples / 48000.0;
    CAPTURE (tail, measured);
    CHECK (measured > 8.0);
    CHECK (tail >= measured);
    CHECK (tail < measured + 0.2);
}

TEST_CASE ("CC 120 All Sound Off stops at once; CC 123 All Notes Off releases")
{
    auto afterMessage = [] (const juce::MidiMessage& message)
    {
        RumblerAudioProcessor processor;
        processor.prepareToPlay (48000.0, 4800);
        juce::MidiBuffer on;
        on.addEvent (juce::MidiMessage::noteOn (1, 36, static_cast<juce::uint8> (100)), 0);
        play (processor, on);

        juce::MidiBuffer panic;
        panic.addEvent (message, 0);
        return play (processor, panic, 2400).getMagnitude (0, 0, 2400);
    };

    CHECK (juce::exactlyEqual (afterMessage (juce::MidiMessage::allSoundOff (1)), 0.0f));
    CHECK (afterMessage (juce::MidiMessage::allNotesOff (1)) > 0.01f);
}

TEST_CASE ("The processor shows what it plays: note, accent, slide, scope and spectrum")
{
    juce::ScopedJuceInitialiser_GUI gui;
    RumblerAudioProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    std::unique_ptr<RumblerAudioProcessorEditor> editor (dynamic_cast<RumblerAudioProcessorEditor*> (processor.createEditor()));

    editor->getDisplay().refresh();
    CHECK (editor->getDisplay().isSilent());
    CHECK (processor.getActivity().note == -1);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 45, static_cast<juce::uint8> (120)), 0);
    for (int block = 0; block < 8; ++block)
    {
        processor.processBlock (buffer, midi);
        midi.clear();
    }

    auto activity = processor.getActivity();
    CHECK (activity.note == 45);
    CHECK (activity.sounding);
    CHECK (activity.accent);
    CHECK_FALSE (activity.slide);

    auto& box = editor->getActivityBox();
    box.refresh();
    CHECK (box.getNoteText() == "A2");
    CHECK (box.isAccentLit());
    CHECK_FALSE (box.isSlideLit());

    // A second, overlapping note slides.
    midi.addEvent (juce::MidiMessage::noteOn (1, 48, static_cast<juce::uint8> (80)), 0);
    processor.processBlock (buffer, midi);
    midi.clear();
    activity = processor.getActivity();
    CHECK (activity.note == 48);
    CHECK (activity.slide);
    CHECK_FALSE (activity.accent);

    std::vector<float> scope (2048);
    for (int channel = 0; channel < 4; ++channel)
    {
        processor.copyScope (channel, scope.data(), static_cast<int> (scope.size()));
        float peak = 0.0f;
        for (const float x : scope)
            peak = std::max (peak, std::abs (x));
        CHECK (peak > 0.001f);
    }
    // The newest scope samples are the last ones the processor wrote.
    processor.copyScope (0, scope.data(), 1);
    CHECK (juce::exactlyEqual (scope[0], buffer.getSample (0, 511)));

    editor->getDisplay().refresh();
    CHECK_FALSE (editor->getDisplay().isSilent());
    const auto& bars = editor->getDisplay().getBars();
    CHECK (*std::max_element (bars.begin(), bars.end()) > 0.5f);
}

TEST_CASE ("CC 1 reaches the mod wheel and the host tempo reaches the synced LFO")
{
    // Mod wheel to LFO depth with depth at 0: the wheel alone makes the Body cutoff wobble.
    const auto wobble = [] (int wheel)
    {
        RumblerAudioProcessor processor;
        const auto set = [&processor] (const char* id, float plain)
        {
            auto* parameter = processor.state.getParameter (id);
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (plain));
        };
        set (rumbler::paramIds::sqMute, 1.0f);
        set (rumbler::paramIds::subMute, 1.0f);
        set (rumbler::paramIds::driveAmount, 0.0f);
        set (rumbler::paramIds::bdCutoff, 400.0f);
        set (rumbler::paramIds::bdEnvAmount, 0.0f);
        set (rumbler::paramIds::bdAmpSustain, 100.0f);
        set (rumbler::paramIds::bdOscMix, 0.0f);
        set (rumbler::paramIds::lfoWave, 3.0f); // square
        set (rumbler::paramIds::lfoRate, 2.0f);
        set (rumbler::paramIds::lfoDepth, 0.0f);
        processor.prepareToPlay (48000.0, 512);

        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, wheel), 0);
        midi.addEvent (juce::MidiMessage::noteOn (1, 45, static_cast<juce::uint8> (100)), 1);
        // RMS over each quarter second (one half of the 2 Hz square), after the first 50 ms.
        std::vector<float> output;
        for (int block = 0; block < 100; ++block)
        {
            processor.processBlock (buffer, midi);
            midi.clear();
            output.insert (output.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + 512);
        }
        std::vector<float> quarterRms;
        for (int quarter = 0; quarter < 4; ++quarter)
        {
            const auto start = output.begin() + 2400 + quarter * 12000;
            double sum = 0.0;
            for (auto it = start; it != start + 12000; ++it)
                sum += static_cast<double> (*it) * *it;
            quarterRms.push_back (static_cast<float> (std::sqrt (sum / 12000.0)));
        }
        return *std::max_element (quarterRms.begin(), quarterRms.end()) / *std::min_element (quarterRms.begin(), quarterRms.end());
    };
    CHECK (wobble (127) > 1.3f);
    CHECK (wobble (0) < 1.1f);

    // The synced rate follows the play head's tempo.
    struct FixedTempo : juce::AudioPlayHead
    {
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (60.0);
            return info;
        }
    };
    FixedTempo playHead;
    RumblerAudioProcessor processor;
    processor.setPlayHead (&playHead);
    auto* sync = processor.state.getParameter (rumbler::paramIds::lfoSync);
    sync->setValueNotifyingHost (1.0f);
    auto* division = processor.state.getParameter (rumbler::paramIds::lfoDivision);
    division->setValueNotifyingHost (division->convertTo0to1 (3.0f)); // 1/4: one cycle a second at 60 BPM
    processor.prepareToPlay (48000.0, 480);
    juce::AudioBuffer<float> buffer (2, 480);
    juce::MidiBuffer midi;
    processor.processBlock (buffer, midi);
    CHECK_THAT (processor.getEngine().getLfo().getRateHz(), Catch::Matchers::WithinRel (1.0, 1e-6));
}

TEST_CASE ("LFO Sync swaps the rate knob between Hz and divisions")
{
    juce::ScopedJuceInitialiser_GUI gui;
    RumblerAudioProcessor processor;
    std::unique_ptr<RumblerAudioProcessorEditor> editor (dynamic_cast<RumblerAudioProcessorEditor*> (processor.createEditor()));
    CHECK (editor->getLfoRateKnob().isVisible());
    CHECK_FALSE (editor->getLfoDivisionKnob().isVisible());
    processor.state.getParameter (rumbler::paramIds::lfoSync)->setValueNotifyingHost (1.0f);
    CHECK_FALSE (editor->getLfoRateKnob().isVisible());
    CHECK (editor->getLfoDivisionKnob().isVisible());
    CHECK (editor->getLfoDivisionKnob().getValueLabel().getText() == "1/8");
}
