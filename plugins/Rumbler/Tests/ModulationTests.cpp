#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "TestHelpers.h"
#include "dsp/Drive.h"
#include "dsp/Lfo.h"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using namespace rumbler;
using testing::Solo;

namespace
{
std::vector<float> runLfo (Lfo& lfo, int numSamples)
{
    std::vector<float> out (static_cast<size_t> (numSamples));
    for (auto& x : out)
        x = lfo.next();
    return out;
}

float minimum (const std::vector<float>& v) { return *std::min_element (v.begin(), v.end()); }
float maximum (const std::vector<float>& v) { return *std::max_element (v.begin(), v.end()); }

// Zero crossings of a bipolar LFO output, upwards, per second.
double lfoRate (const std::vector<float>& v)
{
    return testing::frequencyOf (v);
}
}

TEST_CASE ("Each LFO wave swings the full -1..1 range at its rate")
{
    for (const auto wave : { LfoWave::sine, LfoWave::triangle, LfoWave::saw, LfoWave::square })
    {
        Lfo lfo;
        lfo.prepare (testing::sampleRate);
        lfo.setWave (wave);
        lfo.setRateHz (4.0);
        const auto out = runLfo (lfo, testing::samplesFor (2000.0));
        CHECK_THAT (maximum (out), WithinAbs (1.0, 0.02));
        CHECK_THAT (minimum (out), WithinAbs (-1.0, 0.02));
        CHECK_THAT (lfoRate (out), WithinAbs (4.0, 0.6));
    }
}

TEST_CASE ("The LFO's square and saw steps are smoothed, so they never jump in one sample")
{
    for (const auto wave : { LfoWave::square, LfoWave::saw, LfoWave::sampleAndHold })
    {
        Lfo lfo;
        lfo.prepare (testing::sampleRate);
        lfo.setWave (wave);
        lfo.setRateHz (10.0);
        const auto out = runLfo (lfo, testing::samplesFor (1000.0));
        float largestStep = 0.0f;
        for (size_t i = 1; i < out.size(); ++i)
            largestStep = std::max (largestStep, std::abs (out[i] - out[i - 1]));
        CHECK (largestStep < 0.05f);
    }
}

TEST_CASE ("Sample and hold picks a new level each cycle and holds it")
{
    Lfo lfo;
    lfo.prepare (testing::sampleRate);
    lfo.setWave (LfoWave::sampleAndHold);
    lfo.setRateHz (5.0);
    const int cycle = testing::samplesFor (200.0);
    runLfo (lfo, cycle / 2); // each window below now starts half way through a cycle

    std::vector<float> levels;
    for (int i = 0; i < 6; ++i)
    {
        const auto out = runLfo (lfo, cycle);
        // Between the window's start and the next cycle (at its middle) the level holds.
        levels.push_back (out[static_cast<size_t> (cycle * 3 / 8)]);
        CHECK_THAT (out[static_cast<size_t> (cycle * 3 / 8)], WithinAbs (out[static_cast<size_t> (cycle / 8)], 1.0e-3));
    }
    for (const float level : levels)
        CHECK (std::abs (level) <= 1.0f);
    CHECK (maximum (levels) - minimum (levels) > 0.2f);
}

TEST_CASE ("Retrigger restarts the LFO cycle")
{
    Lfo lfo;
    lfo.prepare (testing::sampleRate);
    lfo.setWave (LfoWave::sine);
    lfo.setRateHz (1.0);
    runLfo (lfo, testing::samplesFor (300.0));
    CHECK (lfo.getPhase() > 0.2);
    lfo.retrigger();
    CHECK (juce::exactlyEqual (lfo.getPhase(), 0.0));
}

TEST_CASE ("Synced LFO rates follow the tempo and the division")
{
    CHECK_THAT (syncedRateHz (3, 120.0), WithinRel (2.0, 1.0e-9));   // 1/4 at 120 BPM: two cycles a second
    CHECK_THAT (syncedRateHz (2, 120.0), WithinRel (4.0, 1.0e-9));   // 1/8
    CHECK_THAT (syncedRateHz (0, 120.0), WithinRel (16.0, 1.0e-9));  // 1/32
    CHECK_THAT (syncedRateHz (7, 120.0), WithinRel (0.125, 1.0e-9)); // 4 bars
    CHECK_THAT (syncedRateHz (5, 90.0), WithinRel (0.375, 1.0e-9));  // 1 bar at 90 BPM
    // Out-of-range divisions and tempos are held to the ends.
    CHECK_THAT (syncedRateHz (99, 120.0), WithinRel (syncedRateHz (7, 120.0), 1.0e-9));
    CHECK_THAT (syncedRateHz (-3, 120.0), WithinRel (syncedRateHz (0, 120.0), 1.0e-9));
    CHECK (syncedRateHz (3, 0.0) > 0.0);
}

TEST_CASE ("Drive at Mix 0 passes the input through untouched")
{
    Drive drive;
    DriveParams p;
    p.amount = 1.0f;
    p.toneHz = 800.0f;
    p.mix = 0.0f;
    drive.setParams (p);
    drive.prepare (testing::sampleRate);
    for (int i = 0; i < 4000; ++i)
    {
        const float x = 0.9f * std::sin (static_cast<float> (i) * 0.05f);
        CHECK (juce::exactlyEqual (drive.process (x), x));
    }
}

TEST_CASE ("Drive Amount 0 is clean, and more Amount saturates more")
{
    CHECK (juce::exactlyEqual (driveShape (0.5f, 0.0f), 0.5f));
    CHECK (juce::exactlyEqual (driveShape (-0.8f, 0.0f), -0.8f));

    // A loud sine through more drive: its peak stays bounded while its RMS rises towards a square's.
    const auto crestFactor = [] (float amount)
    {
        std::vector<float> out;
        for (int i = 0; i < 4800; ++i)
            out.push_back (driveShape (0.8f * std::sin (static_cast<float> (i) * 2.0f * juce::MathConstants<float>::pi * 100.0f / 48000.0f), amount));
        return testing::peak (out) / testing::rms (out);
    };
    CHECK (crestFactor (0.0f) > crestFactor (0.5f));
    CHECK (crestFactor (0.5f) > crestFactor (1.0f));
    CHECK (std::abs (driveShape (1.0f, 1.0f)) < 1.0f);
    CHECK (std::abs (driveShape (10.0f, 1.0f)) < 1.0f);
}

TEST_CASE ("Drive Tone darkens the driven sound")
{
    const auto highContent = [] (float toneHz)
    {
        Drive drive;
        DriveParams p;
        p.amount = 0.8f;
        p.toneHz = toneHz;
        p.mix = 1.0f;
        drive.setParams (p);
        drive.prepare (testing::sampleRate);
        std::vector<float> out;
        for (int i = 0; i < 9600; ++i)
            out.push_back (drive.process (0.7f * std::sin (static_cast<float> (i) * 2.0f * juce::MathConstants<float>::pi * 3000.0f / 48000.0f)));
        out.erase (out.begin(), out.begin() + 4800);
        return testing::rms (out);
    };
    CHECK (highContent (600.0f) < 0.5f * highContent (18000.0f));
}

TEST_CASE ("Drive leaves the Sub clean unless Sub Thru is on")
{
    RumblerParams p;
    p.sub.lowCut = LowCut::off;
    p.sub.drive = 0.0f;
    p.drive.amount = 1.0f;
    p.drive.mix = 1.0f;
    p.drive.toneHz = 18000.0f;

    const auto subNote = [] (const RumblerParams& params)
    {
        RumblerEngine engine;
        testing::prepare (engine, testing::solo (Solo::sub, params));
        engine.noteOn (45, 100);
        testing::render (engine, 100.0);
        return testing::render (engine, 300.0);
    };

    auto clean = p;
    clean.drive.amount = 0.0f;
    const auto reference = subNote (clean);

    p.drive.subThru = false;
    const auto off = subNote (p);
    for (size_t i = 0; i < off.size(); ++i)
        REQUIRE (juce::exactlyEqual (off[i], reference[i]));

    p.drive.subThru = true;
    const auto thru = subNote (p);
    float difference = 0.0f;
    for (size_t i = 0; i < thru.size(); ++i)
        difference = std::max (difference, std::abs (thru[i] - reference[i]));
    CHECK (difference > 0.01f);
}

TEST_CASE ("Drive Amount, Tone and Mix are smoothed")
{
    Drive drive;
    DriveParams p;
    p.amount = 0.0f;
    p.mix = 1.0f;
    p.toneHz = 18000.0f;
    drive.setParams (p);
    drive.prepare (testing::sampleRate);
    for (int i = 0; i < 2000; ++i)
        drive.process (0.5f);

    p.amount = 1.0f;
    p.mix = 0.0f;
    drive.setParams (p);
    float previous = drive.process (0.5f);
    float largestStep = 0.0f;
    for (int i = 0; i < 2000; ++i)
    {
        const float y = drive.process (0.5f);
        largestStep = std::max (largestStep, std::abs (y - previous));
        previous = y;
    }
    CHECK (largestStep < 0.01f);
}

TEST_CASE ("The LFO moves the Body cutoff only when Body Cutoff is the target")
{
    const auto bodyBrightnessSwing = [] (LfoTarget target, float depth)
    {
        RumblerParams p;
        p.drive.amount = 0.0f;
        p.body.cutoffHz = 400.0f;
        p.body.envAmount = 0.0f;
        p.body.ampEnv.sustain = 1.0f;
        p.body.oscMix = 0.0f; // Osc 1 alone, so no beating between the oscillators
        p.body.resonance = 0.0f;
        p.lfo.wave = LfoWave::square;
        p.lfo.rateHz = 2.0f;
        p.lfo.depth = depth;
        p.lfo.target = target;
        RumblerEngine engine;
        testing::prepare (engine, testing::solo (Solo::body, p));
        engine.noteOn (45, 100);
        testing::render (engine, 50.0);
        // RMS in each half of a 2 Hz square cycle.
        std::vector<float> halves;
        for (int i = 0; i < 4; ++i)
            halves.push_back (testing::rms (testing::render (engine, 250.0)));
        return *std::max_element (halves.begin(), halves.end()) / *std::min_element (halves.begin(), halves.end());
    };
    CHECK (bodyBrightnessSwing (LfoTarget::bodyCutoff, 1.0f) > 1.3f);
    CHECK (bodyBrightnessSwing (LfoTarget::bodyCutoff, 0.0f) < 1.1f);
    CHECK (bodyBrightnessSwing (LfoTarget::squelchCutoff, 1.0f) < 1.1f);
}

TEST_CASE ("The LFO on Pitch makes a vibrato around the note")
{
    RumblerParams p;
    p.sub.lowCut = LowCut::off;
    p.sub.octave = 0;
    p.sub.drive = 0.0f;
    p.lfo.wave = LfoWave::square;
    p.lfo.rateHz = 1.0f;
    p.lfo.depth = 1.0f / 12.0f; // one semitone
    p.lfo.target = LfoTarget::pitch;
    p.lfo.retrigger = true;
    RumblerEngine engine;
    testing::prepare (engine, testing::solo (Solo::sub, p));
    engine.noteOn (57, 100); // 220 Hz
    testing::render (engine, 20.0);
    const double high = testing::frequencyOf (testing::render (engine, 440.0));
    testing::render (engine, 40.0);
    const double low = testing::frequencyOf (testing::render (engine, 440.0));
    CHECK_THAT (high, WithinRel (220.0 * std::pow (2.0, 1.0 / 12.0), 0.02));
    CHECK_THAT (low, WithinRel (220.0 * std::pow (2.0, -1.0 / 12.0), 0.02));
}

TEST_CASE ("Retrigger restarts the LFO on each new note but not on slides")
{
    RumblerParams p;
    p.lfo.rateHz = 1.0f;
    p.lfo.retrigger = true;
    p.lfo.wave = LfoWave::saw;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (45, 100);
    testing::render (engine, 700.0);
    engine.noteOn (47, 100); // a slide: the cycle carries on
    testing::render (engine, 5.0);
    CHECK (engine.getLfoValue() > 0.0f); // past the middle of the rising saw
    engine.noteOff (45);
    engine.noteOff (47);
    testing::render (engine, 100.0);
    engine.noteOn (48, 100); // a new note: back to the start (the saw's bottom)
    testing::render (engine, 5.0);
    CHECK (engine.getLfoValue() < -0.8f);
}

TEST_CASE ("The mod wheel raises LFO depth or opens the filters, as routed")
{
    const auto swing = [] (ModWheelTarget target, int wheel)
    {
        RumblerParams p;
        p.drive.amount = 0.0f;
        p.body.cutoffHz = 400.0f;
        p.body.envAmount = 0.0f;
        p.body.ampEnv.sustain = 1.0f;
        p.body.oscMix = 0.0f; // Osc 1 alone, so no beating between the oscillators
        p.lfo.wave = LfoWave::square;
        p.lfo.rateHz = 2.0f;
        p.lfo.depth = 0.0f;
        p.voice.modWheelTarget = target;
        RumblerEngine engine;
        testing::prepare (engine, testing::solo (Solo::body, p));
        engine.modWheel (wheel);
        engine.noteOn (45, 100);
        testing::render (engine, 50.0);
        std::vector<float> halves;
        float brightness = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            const auto out = testing::render (engine, 250.0);
            halves.push_back (testing::rms (out));
            brightness = std::max (brightness, testing::brightness (out));
        }
        return std::pair { *std::max_element (halves.begin(), halves.end()) / *std::min_element (halves.begin(), halves.end()), brightness };
    };
    CHECK (swing (ModWheelTarget::lfoDepth, 127).first > 1.3f);
    CHECK (swing (ModWheelTarget::lfoDepth, 0).first < 1.1f);
    CHECK (swing (ModWheelTarget::off, 127).first < 1.1f);
    // Routed to cutoff, the wheel brightens without wobbling.
    CHECK (swing (ModWheelTarget::cutoff, 127).first < 1.1f);
    CHECK (swing (ModWheelTarget::cutoff, 127).second > 1.2f * swing (ModWheelTarget::cutoff, 0).second);
}

TEST_CASE ("Full LFO, drive and mod wheel stay clean and bounded")
{
    RumblerParams p;
    p.drive.amount = 1.0f;
    p.drive.subThru = true;
    p.lfo.depth = 1.0f;
    p.lfo.rateHz = Lfo::maxRateHz;
    p.voice.modWheelTarget = ModWheelTarget::cutoff;
    for (const auto target : { LfoTarget::bodyCutoff, LfoTarget::squelchCutoff, LfoTarget::pitch, LfoTarget::pulseWidth })
    {
        p.lfo.target = target;
        RumblerEngine engine;
        testing::prepare (engine, p);
        engine.modWheel (127);
        engine.noteOn (36, 127);
        const auto out = testing::render (engine, 500.0);
        CHECK (testing::allClean (out));
        CHECK (testing::peak (out) < 1.5f);
        engine.noteOff (36);
        testing::render (engine, 9000.0);
        CHECK (testing::allClean (testing::render (engine, 100.0)));
    }
}

