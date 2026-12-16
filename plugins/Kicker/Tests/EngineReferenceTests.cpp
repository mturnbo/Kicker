#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstring>
#include <vector>

#include "PluginProcessor.h"
#include "dsp/KickVoice.h"
#include "reference/KickVoice_v0_10_0.h"

namespace
{
// The 0.10.0 engine's view of the current parameters. Fields added since 0.10.0 have no counterpart.
kicker_v0_10_0::KickParams toReference (const kicker::KickParams& p)
{
    kicker_v0_10_0::KickParams r;
    r.tuneHz = p.tuneHz;
    r.shape = p.shape;
    r.decayMs = p.decayMs;
    r.sweepSemitones = p.sweepSemitones;
    r.sweepTimeMs = p.sweepTimeMs;
    r.clickLevel = p.clickLevel;
    r.clickToneHz = p.clickToneHz;
    r.clickLengthMs = p.clickLengthMs;
    r.drive = p.drive;
    r.driveMode = static_cast<kicker_v0_10_0::DriveMode> (p.driveMode);
    r.toneHz = p.toneHz;
    r.levelDb = p.levelDb;
    r.velocitySensitivity = p.velocitySensitivity;
    return r;
}

size_t firstDifference (const std::vector<float>& a, const std::vector<float>& b)
{
    for (size_t i = 0; i < std::min (a.size(), b.size()); ++i)
        if (std::memcmp (&a[i], &b[i], sizeof (float)) != 0)
            return i;
    return a.size() == b.size() ? a.size() : std::min (a.size(), b.size());
}

void checkMatchesReference (const kicker::KickParams& params, double sampleRate)
{
    const int samples = static_cast<int> (1.5 * sampleRate);
    const auto current = kicker::renderKick (params, sampleRate, samples);
    const auto reference = kicker_v0_10_0::renderKick (toReference (params), sampleRate, samples);
    REQUIRE (current.size() == reference.size());
    CHECK (firstDifference (current, reference) == current.size()); // bit-identical, every sample
}
}

TEST_CASE ("Factory presets render bit-identical to the 0.10.0 engine")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;

    for (int index = 0; index < processor.presets.numFactoryPresets(); ++index)
    {
        processor.presets.load (index);
        CAPTURE (processor.presets.currentName());
        const auto params = processor.currentParams();
        REQUIRE (params.holdMs == 0.0f);
        REQUIRE (params.tailLevel == 0.0f);
        for (const double sampleRate : { 44100.0, 48000.0, 96000.0 })
        {
            CAPTURE (sampleRate);
            checkMatchesReference (params, sampleRate);
        }
    }
}

TEST_CASE ("Edge settings render bit-identical to the 0.10.0 engine with the new controls off")
{
    kicker::KickParams p;
    p.tailDecayMs = 2500.0f; // ignored while Tail is off
    p.decayMs = 50.0f;       // shortest decay
    checkMatchesReference (p, 48000.0);
    p.decayMs = 1500.0f; // longest
    p.shape = 1.0f;
    p.driveMode = kicker::DriveMode::fold;
    p.drive = 1.0f;
    checkMatchesReference (p, 48000.0);
    p = {};
    p.clickLevel = 0.0f;
    p.sweepSemitones = 0.0f;
    p.toneHz = 200.0f;
    checkMatchesReference (p, 44100.0);
}

TEST_CASE ("The engine comparison would catch the smallest Tail")
{
    kicker::KickParams p;
    p.tailLevel = 0.01f; // -40 dB, reached 187 ms in
    const auto current = kicker::renderKick (p, 48000.0, 48000);
    const auto reference = kicker_v0_10_0::renderKick (toReference (p), 48000.0, 48000);
    CHECK (firstDifference (current, reference) < current.size());
}

TEST_CASE ("The engine comparison would catch a Hold that shifts the decay")
{
    kicker::KickParams p;
    p.holdMs = 1000.0f / 48000.0f; // one sample
    const auto current = kicker::renderKick (p, 48000.0, 48000);
    const auto reference = kicker_v0_10_0::renderKick (toReference (p), 48000.0, 48000);
    CHECK (firstDifference (current, reference) < current.size());
}
