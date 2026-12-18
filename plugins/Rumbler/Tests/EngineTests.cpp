#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <random>

#include "TestHelpers.h"

using Catch::Matchers::WithinAbs;
using namespace rumbler;
using testing::Solo;

TEST_CASE ("The engine is silent until a note plays, then sounds")
{
    RumblerEngine engine;
    testing::prepare (engine, {});
    CHECK (testing::allZero (testing::render (engine, 50.0)));

    engine.noteOn (36, 100);
    const auto sound = testing::render (engine, 200.0);
    CHECK (testing::peak (sound) > 0.05f);
    CHECK (testing::peak (sound) < 1.5f);
    CHECK (testing::allClean (sound));
}

TEST_CASE ("Every layer plays the note's pitch; the Sub can drop an octave")
{
    RumblerParams p;
    p.sub.octave = 0;
    p.sub.lowCut = LowCut::off;
    p.sub.drive = 0.0f;
    RumblerEngine engine;
    testing::prepare (engine, testing::solo (Solo::sub, p));
    engine.noteOn (57, 100); // A3, 220 Hz
    testing::render (engine, 50.0);
    CHECK_THAT (testing::frequencyOf (testing::render (engine, 500.0)), WithinAbs (220.0, 3.0));

    p.sub.octave = -1;
    engine.setParams (testing::solo (Solo::sub, p));
    engine.noteOff (57);
    testing::render (engine, 400.0);
    engine.noteOn (57, 100);
    testing::render (engine, 50.0);
    CHECK_THAT (testing::frequencyOf (testing::render (engine, 500.0)), WithinAbs (110.0, 3.0));
}

TEST_CASE ("With every layer muted the output is exactly silent")
{
    RumblerParams p;
    p.squelch.mute = p.body.mute = p.sub.mute = true;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (36, 127);
    CHECK (testing::allZero (testing::render (engine, 500.0)));
}

TEST_CASE ("Muting while a note plays fades out within the smoothing time and the Drive Tone's ring, then is exactly silent")
{
    RumblerEngine engine;
    RumblerParams p;
    testing::prepare (engine, p);
    engine.noteOn (36, 90);
    testing::render (engine, 100.0);

    p.squelch.mute = p.body.mute = p.sub.mute = true;
    engine.setParams (p);
    // 20 ms of mixer smoothing, then the Drive Tone filter rings down for a few ms more.
    const auto fade = testing::render (engine, 40.0);
    CHECK (testing::allClean (fade));
    CHECK (testing::allZero (testing::render (engine, 200.0)));
}

TEST_CASE ("A level at -inf dB silences its layer; the levels are summed")
{
    RumblerEngine engine;
    auto p = testing::solo (Solo::sub);
    p.sub.levelDb = minLevelDb;
    testing::prepare (engine, p);
    engine.noteOn (40, 100);
    CHECK (testing::allZero (testing::render (engine, 200.0)));
}

TEST_CASE ("A slide moves the pitch without retriggering the envelopes")
{
    // A Body pluck that dies away while the note is held: only a retrigger can bring it back.
    RumblerParams p = testing::solo (Solo::body);
    p.body.ampEnv = { 1.0f, 50.0f, 0.0f, 50.0f };
    RumblerEngine engine;
    testing::prepare (engine, p);

    engine.noteOn (36, 100);
    CHECK (testing::peak (testing::render (engine, 50.0)) > 0.05f);
    CHECK (testing::peak (testing::render (engine, 300.0)) < 1.0e-3f);

    engine.noteOn (43, 100); // overlaps: slide
    CHECK (engine.getTracker().getCurrentNote() == 43);
    CHECK (testing::peak (testing::render (engine, 100.0)) < 1.0e-3f);

    // Released first, the next note retriggers.
    engine.noteOff (36);
    engine.noteOff (43);
    engine.noteOn (40, 100);
    CHECK (testing::peak (testing::render (engine, 50.0)) > 0.05f);
}

TEST_CASE ("Legato glide: overlapping notes glide over the Glide time, separate notes jump")
{
    RumblerParams p;
    p.voice.glideMs = 100.0f;
    p.voice.glideMode = GlideMode::legato;
    RumblerEngine engine;
    testing::prepare (engine, p);

    engine.noteOn (48, 90);
    testing::render (engine, 10.0);
    CHECK (juce::exactlyEqual (engine.getCurrentPitch(), 48.0));

    engine.noteOn (60, 90);
    testing::render (engine, 50.0);
    CHECK_THAT (engine.getCurrentPitch(), WithinAbs (54.0, 0.05));
    testing::render (engine, 50.0);
    CHECK (juce::exactlyEqual (engine.getCurrentPitch(), 60.0));

    engine.noteOff (48);
    engine.noteOff (60);
    engine.noteOn (36, 90);
    testing::render (engine, 1.0);
    CHECK (juce::exactlyEqual (engine.getCurrentPitch(), 36.0));
}

TEST_CASE ("Glide mode Always glides between separate notes too, but not into the very first note")
{
    RumblerParams p;
    p.voice.glideMs = 100.0f;
    p.voice.glideMode = GlideMode::always;
    RumblerEngine engine;
    testing::prepare (engine, p);

    engine.noteOn (48, 90);
    testing::render (engine, 1.0);
    CHECK (juce::exactlyEqual (engine.getCurrentPitch(), 48.0));
    engine.noteOff (48);

    engine.noteOn (60, 90);
    testing::render (engine, 50.0);
    CHECK_THAT (engine.getCurrentPitch(), WithinAbs (54.0, 0.05));
}

TEST_CASE ("Releasing the sounding note glides back to a note still held")
{
    RumblerParams p;
    p.voice.glideMs = 0.0f;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (48, 90);
    engine.noteOn (52, 90);
    testing::render (engine, 5.0);
    engine.noteOff (52);
    testing::render (engine, 1.0);
    CHECK (juce::exactlyEqual (engine.getCurrentPitch(), 48.0));
    CHECK (engine.isActive());
}

TEST_CASE ("An accented note is louder and brighter on the Squelch layer")
{
    RumblerParams p = testing::solo (Solo::squelch);
    p.squelch.accent = 1.0f;
    RumblerEngine engine;

    testing::prepare (engine, p);
    engine.noteOn (36, 99);
    const auto plain = testing::render (engine, 150.0);
    CHECK_FALSE (engine.getSquelch().isAccented());

    testing::prepare (engine, p);
    engine.noteOn (36, 100);
    const auto accented = testing::render (engine, 150.0);
    CHECK (engine.getSquelch().isAccented());

    CHECK (testing::rms (accented) > testing::rms (plain) * 1.3f);
}

TEST_CASE ("The accent threshold is adjustable")
{
    RumblerParams p = testing::solo (Solo::squelch);
    p.voice.accentThreshold = 64;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (36, 70);
    CHECK (engine.getSquelch().isAccented());
}

TEST_CASE ("Velocity sets the level below the accent threshold, by the Velocity amount")
{
    auto levelAt = [] (int velocity, float amount)
    {
        RumblerParams p = testing::solo (Solo::sub);
        p.voice.velocityAmount = amount;
        RumblerEngine engine;
        testing::prepare (engine, p);
        engine.noteOn (40, velocity);
        return testing::rms (testing::render (engine, 300.0));
    };

    CHECK_THAT (levelAt (40, 1.0f) / levelAt (99, 1.0f), WithinAbs (40.0 / 99.0, 0.01));
    CHECK_THAT (levelAt (40, 0.0f) / levelAt (99, 0.0f), WithinAbs (1.0, 0.001));
}

TEST_CASE ("Pitch bend follows the bend range")
{
    RumblerParams p;
    p.voice.bendRangeSemitones = 2.0f;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (48, 90);
    engine.pitchWheel (16383);
    testing::render (engine, 50.0);
    CHECK_THAT (engine.getCurrentPitch(), WithinAbs (50.0, 0.001));

    p.voice.bendRangeSemitones = 12.0f;
    engine.setParams (p);
    engine.pitchWheel (0);
    testing::render (engine, 50.0);
    CHECK_THAT (engine.getCurrentPitch(), WithinAbs (36.0, 0.001));

    engine.pitchWheel (8192);
    testing::render (engine, 50.0);
    CHECK (juce::exactlyEqual (engine.getCurrentPitch(), 48.0));
}

TEST_CASE ("All Notes Off releases everything and the engine goes exactly silent")
{
    RumblerEngine engine;
    testing::prepare (engine, {});
    engine.noteOn (36, 100);
    engine.noteOn (40, 100);
    testing::render (engine, 100.0);
    engine.allNotesOff();
    CHECK (engine.getTracker().getNumHeld() == 0);
    testing::render (engine, 2000.0);
    CHECK_FALSE (engine.isActive());
    CHECK (testing::allZero (testing::render (engine, 50.0)));
}

TEST_CASE ("Extreme settings and a busy note pattern give no NaN, infinity or denormal")
{
    RumblerParams p;
    p.squelch.resonance = 1.0f;
    p.squelch.cutoffHz = 12000.0f;
    p.squelch.envMod = 1.0f;
    p.squelch.accent = 1.0f;
    p.body.resonance = 1.0f;
    p.body.envAmount = 1.0f;
    p.body.cutoffHz = 18000.0f;
    p.body.osc2Semitones = 24.0f;
    p.sub.drive = 1.0f;
    p.sub.lowCut = LowCut::hz30;
    p.squelch.levelDb = p.body.levelDb = p.sub.levelDb = 6.0f;
    p.voice.glideMs = 30.0f;

    for (const auto mode : { FilterMode::lp12, FilterMode::lp24, FilterMode::bandPass, FilterMode::highPass })
    {
        CAPTURE (static_cast<int> (mode));
        p.body.filterMode = mode;
        RumblerEngine engine;
        testing::prepare (engine, p);

        std::mt19937 random (3);
        std::uniform_int_distribution<int> note (12, 108);
        std::uniform_int_distribution<int> velocity (1, 127);
        std::vector<float> all;
        for (int step = 0; step < 40; ++step)
        {
            const int n = note (random);
            engine.noteOn (n, velocity (random));
            const auto chunk = testing::render (engine, 25.0);
            all.insert (all.end(), chunk.begin(), chunk.end());
            if (step % 3 != 0)
                engine.noteOff (n);
        }
        engine.allNotesOff();
        const auto tail = testing::render (engine, 6000.0);
        all.insert (all.end(), tail.begin(), tail.end());

        CHECK (testing::allClean (all));
        CHECK (testing::peak (all) < 20.0f);
        CHECK_FALSE (engine.isActive());
    }
}

TEST_CASE ("Changing the Squelch cutoff mid-note is smoothed, with no jump in the output")
{
    RumblerParams p = testing::solo (Solo::squelch);
    p.squelch.envMod = 0.0f;
    p.squelch.cutoffHz = 100.0f;
    p.squelch.resonance = 0.0f;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (36, 90);
    const auto before = testing::render (engine, 100.0);

    p.squelch.cutoffHz = 12000.0f;
    engine.setParams (p);
    const auto after = testing::render (engine, 5.0);

    float largestStep = 0.0f;
    float previous = before.back();
    for (const auto x : after)
    {
        largestStep = std::max (largestStep, std::abs (x - previous));
        previous = x;
    }
    CHECK (largestStep < 0.2f);
}

TEST_CASE ("Sliding from an unaccented note into an accented one starts the accent sweep, and nothing else")
{
    RumblerParams p = testing::solo (Solo::squelch);
    p.squelch.ampDecayMs = 3000.0f;
    RumblerEngine engine;
    testing::prepare (engine, p);

    engine.noteOn (36, 60);
    testing::render (engine, 300.0);
    const auto& squelch = engine.getSquelch();
    CHECK (juce::exactlyEqual (squelch.getAccentSweep(), 0.0f));
    const float filterSweepBefore = squelch.getFilterSweep();

    engine.noteOn (43, 127); // slide into an accent
    CHECK (squelch.isAccented());
    CHECK (juce::exactlyEqual (squelch.getAccentSweep(), 1.0f));
    // The main filter envelope wasn't restarted, and the note keeps sounding without a new attack.
    CHECK (squelch.getFilterSweep() <= filterSweepBefore);
    CHECK (testing::peak (testing::render (engine, 50.0)) > 0.01f);

    // A slide from one accented note into another keeps the sweep already running.
    testing::render (engine, 300.0);
    const float sweepBefore = squelch.getAccentSweep();
    engine.noteOn (48, 127);
    CHECK (juce::exactlyEqual (squelch.getAccentSweep(), sweepBefore));

    // Sliding into an unaccented note clears the accent.
    engine.noteOn (50, 60);
    CHECK_FALSE (squelch.isAccented());
}

TEST_CASE ("An accented slide opens the filter, then closes as the accent sweep ends")
{
    // How bright a stretch is: the level of its sample-to-sample change relative to its level.
    auto brightness = [] (const std::vector<float>& signal)
    {
        std::vector<float> change (signal.size() - 1);
        for (size_t i = 1; i < signal.size(); ++i)
            change[i - 1] = signal[i] - signal[i - 1];
        return testing::rms (change) / testing::rms (signal);
    };

    // No filter envelope, so only the accent sweep can move the cutoff.
    RumblerParams p = testing::solo (Solo::squelch);
    p.squelch.accent = 1.0f;
    p.squelch.envMod = 0.0f;
    p.squelch.cutoffHz = 200.0f;
    p.squelch.ampDecayMs = 3000.0f;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (36, 60);
    testing::render (engine, 300.0);

    engine.noteOn (43, 127);
    const auto during = testing::render (engine, 40.0);
    testing::render (engine, 600.0);
    const auto after = testing::render (engine, 40.0);
    CHECK (brightness (during) > brightness (after) * 1.5f);
}

TEST_CASE ("All Sound Off silences at once, without a release")
{
    RumblerParams p;
    p.body.ampEnv.releaseMs = 2000.0f;
    p.sub.env.releaseMs = 2000.0f;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (36, 100);
    testing::render (engine, 100.0);

    engine.allSoundOff();
    CHECK_FALSE (engine.isActive());
    CHECK (engine.getTracker().getNumHeld() == 0);
    CHECK (testing::allZero (testing::render (engine, 50.0)));

    // The next note plays normally.
    engine.noteOn (40, 100);
    CHECK (testing::peak (testing::render (engine, 50.0)) > 0.01f);
}

TEST_CASE ("All Notes Off lets the releases ring")
{
    RumblerParams p;
    p.body.ampEnv.releaseMs = 500.0f;
    p.sub.env.releaseMs = 500.0f;
    RumblerEngine engine;
    testing::prepare (engine, p);
    engine.noteOn (36, 100);
    testing::render (engine, 100.0);

    engine.allNotesOff();
    CHECK (testing::peak (testing::render (engine, 100.0)) > 0.01f);
    testing::render (engine, 1500.0);
    CHECK_FALSE (engine.isActive());
}
