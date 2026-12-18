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
    CHECK (ids.size() == 46);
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

    std::multiset<juce::String> controlIds;
    for (const auto& knob : editor->getKnobs())
        controlIds.insert (knob->getParameterId());
    for (const auto& segments : editor->getSegments())
        controlIds.insert (segments->getParameterId());
    CHECK (editor->getMuteButtons().size() == 3);
    for (const auto* id : { rumbler::paramIds::sqMute, rumbler::paramIds::bdMute, rumbler::paramIds::subMute })
        controlIds.insert (id);

    CHECK (controlIds == parameterIds (processor));

    // Every lane fits inside the window, and controls stay inside their lane.
    for (const auto& lane : editor->getLanes())
    {
        CHECK (editor->getLocalBounds().contains (lane->getBounds()));
        for (auto* child : lane->getChildren())
            CHECK (lane->getLocalBounds().contains (child->getBounds()));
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
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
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
