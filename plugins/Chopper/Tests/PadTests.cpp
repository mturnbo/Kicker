// These tests check exact values on purpose: untouched audio and saved state must come back bit for bit.
#pragma clang diagnostic ignored "-Wfloat-equal"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "PluginProcessor.h"
#include "SliceEngine.h"
#include "TestHelpers.h"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace
{
constexpr double rate = 44100.0;
constexpr int blockSize = 256;

using AllSettings = std::array<chopper::PadSettings, chopper::numPads>;

// Settings that leave the audio untouched, so output can be compared with the sample exactly.
AllSettings plainSettings()
{
    AllSettings settings;
    for (auto& s : settings)
    {
        s.fadeInMs = 0.0f;
        s.fadeOutMs = 0.0f;
        s.velSens = 0.0f;
    }
    return settings;
}

// A sample whose every value is different, so reversal and resampling show.
chopper::Sample makeSample (int channels, int numSamples)
{
    chopper::Sample sample;
    sample.fileName = "test.wav";
    sample.originalSampleRate = rate;
    sample.playbackSampleRate = rate;
    sample.original.setSize (channels, numSamples);
    juce::Random random (42);
    for (int channel = 0; channel < channels; ++channel)
        for (int i = 0; i < numSamples; ++i)
            sample.original.setSample (channel, i, random.nextFloat() * 1.6f - 0.8f);
    sample.playback = sample.original;
    return sample;
}

juce::AudioBuffer<float> renderEngine (chopper::SliceEngine& engine, const chopper::Sample& sample, int numSamples,
                                       const AllSettings& settings)
{
    juce::AudioBuffer<float> out (2, numSamples);
    out.clear();
    for (int start = 0; start < numSamples; start += blockSize)
        engine.render (sample, out, start, juce::jmin (blockSize, numSamples - start), settings);
    return out;
}

float peak (const juce::AudioBuffer<float>& buffer, int start, int length)
{
    return juce::jmax (buffer.getMagnitude (0, start, length), buffer.getMagnitude (1, start, length));
}

juce::AudioBuffer<float> sine (double frequency, int numSamples)
{
    juce::AudioBuffer<float> buffer (1, numSamples);
    for (int i = 0; i < numSamples; ++i)
        buffer.setSample (0, i, static_cast<float> (0.5 * std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate)));
    return buffer;
}

float rms (const juce::AudioBuffer<float>& buffer, int start, int length)
{
    return buffer.getRMSLevel (0, start, length);
}

void setParameter (ChopperAudioProcessor& processor, int pad, const char* name, float value)
{
    auto* parameter = processor.state.getParameter (chopper::padParameterId (pad, name));
    REQUIRE (parameter != nullptr);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

float getParameter (ChopperAudioProcessor& processor, int pad, const char* name)
{
    return processor.state.getRawParameterValue (chopper::padParameterId (pad, name))->load();
}

struct PadFixture
{
    testing::TemporaryFolder folder;
    ChopperAudioProcessor processor;

    PadFixture() { processor.prepareToPlay (rate, blockSize); }

    void load (int channels, int numSamples)
    {
        const auto file = testing::writeAudioFile (folder.directory.getChildFile ("loop.wav"),
                                                   testing::makeSignal (channels, numSamples, rate), rate);
        REQUIRE (processor.loadFile (file).wasOk());
    }

    // Makes every pad play its slice untouched.
    void plain()
    {
        for (int pad = 0; pad < chopper::numPads; ++pad)
        {
            setParameter (processor, pad, chopper::padParam::fadeIn, 0.0f);
            setParameter (processor, pad, chopper::padParam::fadeOut, 0.0f);
            setParameter (processor, pad, chopper::padParam::velSens, 0.0f);
        }
    }

    // Renders blocks with the given MIDI events, at absolute sample positions.
    juce::AudioBuffer<float> render (int numBlocks, const std::vector<std::pair<int, juce::MidiMessage>>& events = {})
    {
        juce::AudioBuffer<float> out (2, numBlocks * blockSize);
        juce::AudioBuffer<float> block (2, blockSize);
        for (int b = 0; b < numBlocks; ++b)
        {
            juce::MidiBuffer midi;
            for (const auto& [at, message] : events)
                if (at >= b * blockSize && at < (b + 1) * blockSize)
                    midi.addEvent (message, at - b * blockSize);
            processor.processBlock (block, midi);
            for (int channel = 0; channel < 2; ++channel)
                out.copyFrom (channel, b * blockSize, block, channel, 0, blockSize);
        }
        return out;
    }
};

juce::MidiMessage on (int note, float velocity = 1.0f) { return juce::MidiMessage::noteOn (1, note, velocity); }
juce::MidiMessage off (int note) { return juce::MidiMessage::noteOff (1, note); }
}

TEST_CASE ("Pads sit on C1 to D#2 in Drum Rack order")
{
    CHECK (chopper::padForNote (36) == 0);
    CHECK (chopper::padForNote (51) == 15);
    CHECK (chopper::padForNote (35) == -1);
    CHECK (chopper::padForNote (52) == -1);
    CHECK (chopper::padForNote (60) == -1);

    CHECK (chopper::noteNameForPad (0) == "C1");
    CHECK (chopper::noteNameForPad (1) == "C#1");
    CHECK (chopper::noteNameForPad (5) == "F1");
    CHECK (chopper::noteNameForPad (11) == "B1");
    CHECK (chopper::noteNameForPad (12) == "C2");
    CHECK (chopper::noteNameForPad (15) == "D#2");
}

TEST_CASE ("Default slices are even 0.5 s chops, cut at the end of the sample")
{
    SECTION ("a 4.21 s loop fills nine pads, the last one short")
    {
        const auto slices = chopper::defaultSlices (4.21);
        for (int pad = 0; pad < 8; ++pad)
        {
            CHECK (slices[static_cast<size_t> (pad)].start == pad * 0.5);
            CHECK (slices[static_cast<size_t> (pad)].end == pad * 0.5 + 0.5);
        }
        CHECK (slices[8].start == 4.0);
        CHECK (slices[8].end == 4.21);
        for (int pad = 9; pad < chopper::numPads; ++pad)
            CHECK (slices[static_cast<size_t> (pad)].isEmpty());
    }
    SECTION ("a sample shorter than one chop is all on pad 1")
    {
        const auto slices = chopper::defaultSlices (0.3);
        CHECK (slices[0].start == 0.0);
        CHECK (slices[0].end == 0.3);
        CHECK (slices[1].isEmpty());
    }
    SECTION ("a sample of exactly 1 s fills two pads")
    {
        const auto slices = chopper::defaultSlices (1.0);
        CHECK (slices[1].end == 1.0);
        CHECK (slices[2].isEmpty());
    }
    SECTION ("a 10 s sample fills all 16 pads")
    {
        const auto slices = chopper::defaultSlices (10.0);
        CHECK (slices[15].start == 7.5);
        CHECK (slices[15].end == 8.0);
    }
    SECTION ("no sample, no slices")
    {
        for (const auto& slice : chopper::defaultSlices (0.0))
            CHECK (slice.isEmpty());
    }
}

TEST_CASE ("A one-shot pad plays its slice to the end and ignores note-off")
{
    const auto sample = makeSample (2, 4000);
    auto settings = plainSettings();
    chopper::SliceEngine engine;
    engine.prepare (rate);

    engine.noteOn (0, 1.0f, 1000, 2000, settings);
    engine.noteOff (0, settings);
    const auto out = renderEngine (engine, sample, 3000, settings);
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < 1000; ++i)
            REQUIRE (juce::exactlyEqual (out.getSample (channel, i), sample.playback.getSample (channel, 1000 + i)));
    CHECK (peak (out, 1000, 2000) == 0.0f);
    CHECK (engine.getNumActiveVoices() == 0);
}

TEST_CASE ("A gate pad plays until note-off, then releases over its fade-out")
{
    const auto sample = makeSample (1, 20000);
    auto settings = plainSettings();
    settings[0].gate = true;
    settings[0].fadeOutMs = 10.0f;
    const int release = juce::roundToInt (0.010 * rate);
    chopper::SliceEngine engine;
    engine.prepare (rate);

    engine.noteOn (0, 1.0f, 0, 20000, settings);
    auto out = renderEngine (engine, sample, 1024, settings);
    for (int i = 0; i < 1024; ++i)
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample.playback.getSample (0, i)));

    engine.noteOff (0, settings);
    out = renderEngine (engine, sample, 2048, settings);
    // The release ramps down from full level to silence.
    CHECK_THAT (out.getSample (0, 0), WithinAbs (sample.playback.getSample (0, 1024), 1.0e-6));
    const int mid = release / 2;
    CHECK_THAT (out.getSample (0, mid), WithinAbs (sample.playback.getSample (0, 1024 + mid) * (release - mid) / static_cast<float> (release), 1.0e-6));
    CHECK (peak (out, release, 2048 - release) == 0.0f);
    CHECK (engine.getNumActiveVoices() == 0);
}

TEST_CASE ("A gate pad whose slice runs out before note-off stops at the slice end")
{
    const auto sample = makeSample (1, 4000);
    auto settings = plainSettings();
    settings[0].gate = true;
    chopper::SliceEngine engine;
    engine.prepare (rate);
    engine.noteOn (0, 1.0f, 0, 1000, settings);
    const auto out = renderEngine (engine, sample, 2000, settings);
    CHECK (peak (out, 0, 900) > 0.1f);
    CHECK (peak (out, 1000, 1000) == 0.0f);
    CHECK (engine.getNumActiveVoices() == 0);
}

TEST_CASE ("A reversed pad plays its slice backwards")
{
    const auto sample = makeSample (2, 4000);
    auto settings = plainSettings();
    settings[3].reverse = true;
    chopper::SliceEngine engine;
    engine.prepare (rate);

    engine.noteOn (3, 1.0f, 500, 1500, settings);
    const auto out = renderEngine (engine, sample, 2000, settings);
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < 1000; ++i)
            REQUIRE (juce::exactlyEqual (out.getSample (channel, i), sample.playback.getSample (channel, 1499 - i)));
    CHECK (peak (out, 1000, 1000) == 0.0f);
}

TEST_CASE ("Pitch changes speed: an octave up plays the slice in half the time")
{
    const auto sample = makeSample (1, 8000);
    auto settings = plainSettings();
    chopper::SliceEngine engine;
    engine.prepare (rate);

    SECTION ("+12 st")
    {
        settings[0].pitch = 12.0f;
        CHECK (chopper::SliceEngine::pitchRatio (settings[0]) == 2.0);
        engine.noteOn (0, 1.0f, 0, 2000, settings);
        const auto out = renderEngine (engine, sample, 3000, settings);
        for (int i = 0; i < 1000; ++i)
            REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample.playback.getSample (0, 2 * i)));
        CHECK (peak (out, 1000, 2000) == 0.0f);
    }
    SECTION ("-12 st")
    {
        settings[0].pitch = -12.0f;
        engine.noteOn (0, 1.0f, 0, 1000, settings);
        const auto out = renderEngine (engine, sample, 3000, settings);
        for (int i = 0; i < 2000; i += 2)
            REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample.playback.getSample (0, i / 2)));
        CHECK (out.getMagnitude (0, 1990, 10) > 0.0f);
        CHECK (peak (out, 2000, 1000) == 0.0f);
    }
    SECTION ("fine tune")
    {
        settings[0].fine = 100.0f;
        settings[0].pitch = 11.0f;
        CHECK_THAT (chopper::SliceEngine::pitchRatio (settings[0]), WithinRel (2.0, 1.0e-12));
        settings[0].fine = -50.0f;
        settings[0].pitch = 0.0f;
        CHECK_THAT (chopper::SliceEngine::pitchRatio (settings[0]), WithinRel (std::pow (2.0, -0.5 / 12.0), 1.0e-12));
    }
}

TEST_CASE ("Retriggering a pad fades its previous hit out and plays the new one")
{
    const auto sample = makeSample (1, 20000);
    auto settings = plainSettings();
    chopper::SliceEngine engine;
    engine.prepare (rate);

    engine.noteOn (0, 1.0f, 10000, 20000, settings);
    renderEngine (engine, sample, 512, settings);
    engine.noteOn (0, 1.0f, 0, 10000, settings);
    CHECK (engine.getNumActiveVoices() == 2);

    const auto out = renderEngine (engine, sample, 1024, settings);
    const int fade = juce::roundToInt (chopper::SliceEngine::cutFadeSeconds * rate);
    // During the fade, the old hit is still there, getting quieter.
    CHECK_FALSE (juce::exactlyEqual (out.getSample (0, 1), sample.playback.getSample (0, 1)));
    for (int i = fade; i < 1024; ++i)
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample.playback.getSample (0, i)));
    CHECK (engine.getNumActiveVoices() == 1);
}

TEST_CASE ("Different pads overlap; a choke group cuts the others in its group")
{
    const auto sample = makeSample (1, 20000);
    auto settings = plainSettings();
    chopper::SliceEngine engine;
    engine.prepare (rate);
    const int fade = juce::roundToInt (chopper::SliceEngine::cutFadeSeconds * rate);

    SECTION ("no choke groups: both play")
    {
        engine.noteOn (0, 1.0f, 0, 10000, settings);
        engine.noteOn (1, 1.0f, 10000, 20000, settings);
        renderEngine (engine, sample, fade * 4, settings);
        CHECK (engine.isPadPlaying (0));
        CHECK (engine.isPadPlaying (1));
    }
    SECTION ("same group: the new pad cuts the old")
    {
        settings[0].chokeGroup = 1;
        settings[1].chokeGroup = 1;
        settings[2].chokeGroup = 2;
        engine.noteOn (0, 1.0f, 0, 10000, settings);
        engine.noteOn (2, 1.0f, 0, 10000, settings);
        engine.noteOn (1, 1.0f, 10000, 20000, settings);
        CHECK_FALSE (engine.isPadPlaying (0));
        const auto out = renderEngine (engine, sample, fade * 4, settings);
        CHECK (engine.getNumActiveVoices() == 2);
        CHECK (engine.isPadPlaying (1));
        CHECK (engine.isPadPlaying (2)); // another group plays on

        // After the fade, the output is pads 2 and 3 only.
        for (int i = fade; i < fade * 4; ++i)
            REQUIRE_THAT (out.getSample (0, i),
                          WithinAbs (sample.playback.getSample (0, 10000 + i) + sample.playback.getSample (0, i), 1.0e-6));
    }
    SECTION ("a pad with no group doesn't choke, and isn't choked")
    {
        settings[1].chokeGroup = 1;
        engine.noteOn (0, 1.0f, 0, 10000, settings);
        engine.noteOn (1, 1.0f, 0, 10000, settings);
        CHECK (engine.isPadPlaying (0));
    }
}

TEST_CASE ("All 16 pads can play at once, and fast rolls never run out of voices")
{
    const auto sample = makeSample (1, 20000);
    auto settings = plainSettings();
    chopper::SliceEngine engine;
    engine.prepare (rate);
    for (int pad = 0; pad < chopper::numPads; ++pad)
        engine.noteOn (pad, 1.0f, 0, 20000, settings);
    CHECK (engine.getNumActiveVoices() == 16);

    for (int hit = 0; hit < 100; ++hit)
        engine.noteOn (hit % chopper::numPads, 1.0f, 0, 20000, settings);
    CHECK (engine.getNumActiveVoices() <= chopper::SliceEngine::maxVoices);
    for (int pad = 0; pad < chopper::numPads; ++pad)
        CHECK (engine.isPadPlaying (pad));
}

TEST_CASE ("Velocity sensitivity sets how much velocity changes the level")
{
    CHECK (chopper::SliceEngine::velocityGain (0.5f, 0.0f) == 1.0f);
    CHECK (chopper::SliceEngine::velocityGain (0.5f, 100.0f) == 0.5f);
    CHECK_THAT (chopper::SliceEngine::velocityGain (0.5f, 70.0f), WithinAbs (0.65f, 1.0e-6));
    CHECK (chopper::SliceEngine::velocityGain (1.0f, 70.0f) == 1.0f);

    const auto sample = makeSample (1, 4000);
    auto settings = plainSettings();
    settings[0].velSens = 100.0f;
    chopper::SliceEngine engine;
    engine.prepare (rate);
    engine.noteOn (0, 0.25f, 0, 1000, settings);
    const auto out = renderEngine (engine, sample, 1000, settings);
    for (int i = 0; i < 1000; i += 7)
        REQUIRE_THAT (out.getSample (0, i), WithinAbs (0.25f * sample.playback.getSample (0, i), 1.0e-6));
}

TEST_CASE ("Volume and pan set each side's level")
{
    CHECK (chopper::SliceEngine::panGains (0.0f) == std::pair { 1.0f, 1.0f });
    CHECK (chopper::SliceEngine::panGains (-100.0f) == std::pair { 1.0f, 0.0f });
    CHECK (chopper::SliceEngine::panGains (50.0f) == std::pair { 0.5f, 1.0f });

    const auto sample = makeSample (1, 4000);
    auto settings = plainSettings();
    chopper::SliceEngine engine;
    engine.prepare (rate);

    SECTION ("hard right, -6 dB")
    {
        settings[0].pan = 100.0f;
        settings[0].volumeDb = -6.0f;
        engine.noteOn (0, 1.0f, 0, 1000, settings);
        const auto out = renderEngine (engine, sample, 1000, settings);
        CHECK (out.getMagnitude (0, 0, 1000) == 0.0f);
        const float gain = juce::Decibels::decibelsToGain (-6.0f);
        for (int i = 0; i < 1000; i += 7)
            REQUIRE_THAT (out.getSample (1, i), WithinAbs (gain * sample.playback.getSample (0, i), 1.0e-6));
    }
    SECTION ("the lowest volume is silence")
    {
        settings[0].volumeDb = chopper::minVolumeDb;
        engine.noteOn (0, 1.0f, 0, 1000, settings);
        CHECK (peak (renderEngine (engine, sample, 1000, settings), 0, 1000) == 0.0f);
    }
}

TEST_CASE ("Fade in ramps up from the start; a one-shot's fade out ramps down to the slice end")
{
    const auto sample = makeSample (1, 4000);
    auto settings = plainSettings();
    settings[0].fadeInMs = 10.0f;
    settings[0].fadeOutMs = 10.0f;
    const int fade = juce::roundToInt (0.010 * rate);
    chopper::SliceEngine engine;
    engine.prepare (rate);
    engine.noteOn (0, 1.0f, 0, 2000, settings);
    const auto out = renderEngine (engine, sample, 2000, settings);

    CHECK (out.getSample (0, 0) == 0.0f);
    const float halfway = static_cast<float> (fade / 2) / static_cast<float> (fade);
    CHECK_THAT (out.getSample (0, fade / 2), WithinAbs (halfway * sample.playback.getSample (0, fade / 2), 1.0e-6));
    CHECK (juce::exactlyEqual (out.getSample (0, 1000), sample.playback.getSample (0, 1000)));
    const int nearEnd = 2000 - fade / 2;
    CHECK_THAT (out.getSample (0, nearEnd), WithinAbs (halfway * sample.playback.getSample (0, nearEnd), 1.0e-6));
    CHECK (std::abs (out.getSample (0, 1999)) < std::abs (sample.playback.getSample (0, 1999)) * 0.01f + 1.0e-6f);
}

TEST_CASE ("The filter: low-pass keeps the lows and cuts the highs, high-pass the opposite")
{
    chopper::Sample sample;
    sample.originalSampleRate = sample.playbackSampleRate = rate;
    const int length = 44100;
    auto settings = plainSettings();
    settings[0].cutoff = 1000.0f;
    chopper::SliceEngine engine;
    engine.prepare (rate);

    const auto level = [&] (double frequency)
    {
        sample.playback = sine (frequency, length);
        engine.stopAll();
        engine.noteOn (0, 1.0f, 0, length, settings);
        const auto out = renderEngine (engine, sample, length, settings);
        return rms (out, length / 2, length / 4) / rms (sample.playback, length / 2, length / 4);
    };

    SECTION ("low-pass at 1 kHz")
    {
        CHECK (level (100.0) > 0.95f);
        CHECK (level (10000.0) < 0.02f);
    }
    SECTION ("high-pass at 1 kHz")
    {
        settings[0].highPass = true;
        CHECK (level (100.0) < 0.02f);
        CHECK (level (10000.0) > 0.95f);
    }
    SECTION ("resonance boosts the cutoff")
    {
        const float flat = level (1000.0);
        settings[0].resonance = 100.0f;
        CHECK (level (1000.0) > flat * 5.0f);
    }
    SECTION ("fully open, the filter leaves the audio untouched")
    {
        settings[0].cutoff = chopper::maxCutoff;
        sample.playback = sine (15000.0, length);
        engine.noteOn (0, 1.0f, 0, length, settings);
        const auto out = renderEngine (engine, sample, 2000, settings);
        for (int i = 0; i < 2000; ++i)
            REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample.playback.getSample (0, i)));
    }
}

TEST_CASE ("MIDI notes play the pads' slices from the exact sample they arrive on")
{
    PadFixture f;
    f.load (2, 44100 * 2);
    f.plain();
    const auto sample = f.processor.getSample();
    const int half = 22050;

    const auto out = f.render (400, { { 300, on (37) } }); // pad 2: 0.5 s to 1.0 s
    CHECK (peak (out, 0, 300) == 0.0f);
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < half; i += 3)
            REQUIRE (juce::exactlyEqual (out.getSample (channel, 300 + i), sample->playback.getSample (channel, half + i)));
    CHECK (peak (out, 300 + half, out.getNumSamples() - 300 - half) == 0.0f);
    CHECK (f.processor.getPadHitCount (1) == 1);
    CHECK (f.processor.getPadHitCount (0) == 0);
    CHECK (f.processor.getMidiNoteCount() == 1);
    CHECK_FALSE (f.processor.isPlaying()); // pads leave the transport alone
}

TEST_CASE ("Notes outside C1 to D#2, and pads with no slice, are silent")
{
    PadFixture f;
    f.load (1, 44100); // 1 s: pads 1 and 2 only
    const auto out = f.render (8, { { 0, on (35) }, { 10, on (52) }, { 20, on (60) }, { 30, on (38) } });
    CHECK (peak (out, 0, out.getNumSamples()) == 0.0f);
    CHECK (f.processor.getMidiNoteCount() == 4); // the MIDI light still shows them
    CHECK (f.processor.getPadHitCount (2) == 1);
}

TEST_CASE ("MIDI note-off releases a gate pad")
{
    PadFixture f;
    f.load (1, 44100);
    f.plain();
    setParameter (f.processor, 0, chopper::padParam::mode, 1.0f);
    const auto out = f.render (40, { { 0, on (36) }, { 2000, off (36) } });
    CHECK (peak (out, 1900, 100) > 0.05f);
    CHECK (peak (out, 2100, out.getNumSamples() - 2100) == 0.0f);
}

TEST_CASE ("Clicking a pad auditions it; a gate pad plays until the click ends")
{
    PadFixture f;
    f.load (1, 44100);
    f.plain();
    setParameter (f.processor, 1, chopper::padParam::mode, 1.0f);

    f.processor.startAudition (1);
    auto out = f.render (4);
    CHECK (peak (out, 0, out.getNumSamples()) > 0.1f);
    CHECK (f.processor.getPadHitCount (1) == 1);
    CHECK (f.processor.getNumActiveVoices() == 1);

    f.processor.stopAudition (1);
    out = f.render (4);
    CHECK (peak (out, 0, out.getNumSamples()) == 0.0f);
    CHECK (f.processor.getNumActiveVoices() == 0);
}

TEST_CASE ("Pad parameters are named for hosts and have the planned ranges and defaults")
{
    ChopperAudioProcessor processor;
    auto* pitch = dynamic_cast<juce::AudioParameterFloat*> (processor.state.getParameter ("pad6_pitch"));
    REQUIRE (pitch != nullptr);
    CHECK (pitch->getName (100) == "Pad 6 Pitch");
    CHECK (pitch->range.start == -24.0f);
    CHECK (pitch->range.end == 24.0f);
    CHECK (pitch->getCurrentValueAsText() == "0 st");

    CHECK (processor.getParameters().size() == chopper::numPads * 13);
    // Hosts start parameters from the normalised default, which round-trips through the skew with float error.
    CHECK_THAT (getParameter (processor, 15, chopper::padParam::fadeIn), WithinAbs (2.0f, 1.0e-5));
    CHECK_THAT (getParameter (processor, 15, chopper::padParam::fadeOut), WithinAbs (15.0f, 1.0e-4));
    CHECK_THAT (getParameter (processor, 15, chopper::padParam::cutoff), WithinAbs (20000.0f, 1.0e-2));
    CHECK_THAT (getParameter (processor, 15, chopper::padParam::velSens), WithinAbs (70.0f, 1.0e-4));
    CHECK_THAT (getParameter (processor, 15, chopper::padParam::volume), WithinAbs (0.0f, 1.0e-4));
    CHECK (processor.state.getParameter ("pad1_volume")->getCurrentValueAsText() == "0.0 dB");
    CHECK (processor.state.getParameter ("pad1_fadeIn")->getCurrentValueAsText() == "2 ms");
    auto* fadeIn = processor.state.getParameter ("pad1_fadeIn");
    CHECK (fadeIn->getText (fadeIn->convertTo0to1 (2.5f), 20) == "2.5 ms");
    CHECK (fadeIn->getText (fadeIn->convertTo0to1 (120.0f), 20) == "120 ms");

    auto* choke = dynamic_cast<juce::AudioParameterChoice*> (processor.state.getParameter ("pad1_choke"));
    REQUIRE (choke != nullptr);
    CHECK (choke->choices == juce::StringArray { "Off", "A", "B", "C" });

    auto* volume = processor.state.getParameter ("pad1_volume");
    CHECK (volume->getText (0.0f, 20) == "-inf dB");
    CHECK (volume->getValueForText ("-inf") == 0.0f);
    auto* pan = processor.state.getParameter ("pad1_pan");
    CHECK (pan->getText (pan->getDefaultValue(), 20) == "C");
    CHECK_THAT (pan->convertFrom0to1 (pan->getValueForText ("L50")), WithinAbs (-50.0f, 1.0e-4));
    auto* cutoff = processor.state.getParameter ("pad1_cutoff");
    CHECK (cutoff->getText (cutoff->convertTo0to1 (12000.0f), 20) == "12.0 kHz");
}

TEST_CASE ("Pad parameters and slices come back with the state")
{
    PadFixture f;
    f.load (2, 44100 * 3);
    setParameter (f.processor, 5, chopper::padParam::pitch, 3.0f);
    setParameter (f.processor, 5, chopper::padParam::fine, -12.0f);
    setParameter (f.processor, 5, chopper::padParam::direction, 1.0f);
    setParameter (f.processor, 2, chopper::padParam::choke, 2.0f);
    setParameter (f.processor, 2, chopper::padParam::cutoff, 1234.0f);
    f.processor.setSlice (5, { 0.123456789012345, 2.987654321098765 });
    f.processor.setSlice (9, {});

    juce::MemoryBlock saved;
    f.processor.getStateInformation (saved);

    ChopperAudioProcessor restored;
    restored.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    CHECK (getParameter (restored, 5, chopper::padParam::pitch) == 3.0f);
    CHECK (getParameter (restored, 5, chopper::padParam::fine) == -12.0f);
    CHECK (getParameter (restored, 5, chopper::padParam::direction) == 1.0f);
    CHECK (getParameter (restored, 2, chopper::padParam::choke) == 2.0f);
    CHECK_THAT (getParameter (restored, 2, chopper::padParam::cutoff), WithinRel (1234.0f, 1.0e-5f));
    CHECK (getParameter (restored, 0, chopper::padParam::pitch) == 0.0f);

    const auto original = f.processor.getSlices();
    const auto slices = restored.getSlices();
    for (size_t pad = 0; pad < slices.size(); ++pad)
    {
        CHECK (slices[pad].start == original[pad].start);
        CHECK (slices[pad].end == original[pad].end);
    }
    CHECK (slices[5].start == 0.123456789012345);
    CHECK (slices[9].isEmpty());
}

TEST_CASE ("Loading a file resets the slices to even chops; restoring a state from before the pads uses defaults")
{
    PadFixture f;
    f.load (1, 44100 * 3);
    f.processor.setSlice (0, { 1.0, 1.25 });
    setParameter (f.processor, 0, chopper::padParam::pitch, 7.0f);
    f.load (1, 44100); // 1 s
    CHECK (f.processor.getSlice (0).start == 0.0);
    CHECK (f.processor.getSlice (0).end == 0.5);
    CHECK (f.processor.getSlice (2).isEmpty());
    CHECK (getParameter (f.processor, 0, chopper::padParam::pitch) == 7.0f); // a new sample keeps the sound

    // A version 1 state has only the sample.
    juce::MemoryBlock saved;
    f.processor.getStateInformation (saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), static_cast<int> (saved.getSize()));
    REQUIRE (xml != nullptr);
    xml->setAttribute ("version", 1);
    xml->removeChildElement (xml->getChildByName ("Parameters"), true);
    xml->removeChildElement (xml->getChildByName ("Slices"), true);
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);

    ChopperAudioProcessor restored;
    setParameter (restored, 0, chopper::padParam::pitch, -5.0f);
    restored.setStateInformation (old.getData(), static_cast<int> (old.getSize()));
    REQUIRE (restored.getSample() != nullptr);
    CHECK (restored.getSlice (1).end == 1.0);
    CHECK (restored.getSlice (2).isEmpty());
    CHECK (getParameter (restored, 0, chopper::padParam::pitch) == 0.0f);
}

TEST_CASE ("Saved slices that make no sense are left empty")
{
    PadFixture f;
    f.load (1, 44100);
    juce::MemoryBlock saved;
    f.processor.getStateInformation (saved);
    auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), static_cast<int> (saved.getSize()));
    REQUIRE (xml != nullptr);
    auto* slices = xml->getChildByName ("Slices");
    REQUIRE (slices != nullptr);
    slices->getChildElement (0)->setAttribute ("start", "nan");
    slices->getChildElement (1)->setAttribute ("end", 1.0e9);
    slices->getChildElement (2)->setAttribute ("pad", 99);
    juce::MemoryBlock damaged;
    juce::AudioProcessor::copyXmlToBinary (*xml, damaged);

    ChopperAudioProcessor restored;
    restored.prepareToPlay (rate, blockSize);
    restored.setStateInformation (damaged.getData(), static_cast<int> (damaged.getSize()));
    CHECK (restored.getSlice (0).isEmpty());
    CHECK (restored.getSlice (1).isEmpty());

    // Playing them is safe.
    juce::AudioBuffer<float> block (2, blockSize);
    juce::MidiBuffer midi;
    for (int note = 36; note < 52; ++note)
        midi.addEvent (on (note), note - 36);
    restored.processBlock (block, midi);
    CHECK (block.getMagnitude (0, blockSize) == 0.0f);
}
