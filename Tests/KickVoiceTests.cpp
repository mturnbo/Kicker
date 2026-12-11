#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

#include "dsp/KickVoice.h"

namespace
{
std::vector<float> renderKick (kicker::KickVoice& voice, double seconds, double sampleRate)
{
    std::vector<float> out (static_cast<size_t> (seconds * sampleRate));
    voice.render (out.data(), static_cast<int> (out.size()));
    return out;
}

float peakOf (const std::vector<float>& x, size_t begin, size_t end)
{
    float peak = 0.0f;
    for (size_t i = begin; i < std::min (end, x.size()); ++i)
        peak = std::max (peak, std::abs (x[i]));
    return peak;
}

float maxJump (const std::vector<float>& x, size_t begin, size_t end)
{
    float jump = 0.0f;
    for (size_t i = std::max<size_t> (begin, 1); i < std::min (end, x.size()); ++i)
        jump = std::max (jump, std::abs (x[i] - x[i - 1]));
    return jump;
}

// Average frequency from interpolated positive-going zero crossings in [begin, end).
double measureFrequency (const std::vector<float>& x, size_t begin, size_t end, double sampleRate)
{
    std::vector<double> crossings;
    for (size_t i = begin + 1; i < end; ++i)
        if (x[i - 1] <= 0.0f && x[i] > 0.0f)
            crossings.push_back (static_cast<double> (i - 1) + x[i - 1] / (x[i - 1] - x[i]));

    if (crossings.size() < 2)
        return 0.0;

    return sampleRate * static_cast<double> (crossings.size() - 1) / (crossings.back() - crossings.front());
}

double toDb (float gain) { return 20.0 * std::log10 (std::max (gain, 1.0e-12f)); }
}

TEST_CASE ("KickVoice is silent before any note")
{
    kicker::KickVoice voice;
    voice.prepare (48000.0);

    REQUIRE_FALSE (voice.isActive());
    const auto out = renderKick (voice, 0.1, 48000.0);
    REQUIRE (peakOf (out, 0, out.size()) == 0.0f);
}

TEST_CASE ("Default kick at common sample rates")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    CAPTURE (sampleRate);

    kicker::KickParams params;
    kicker::KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (params);
    voice.trigger (127);
    REQUIRE (voice.isActive());

    const auto out = renderKick (voice, 1.0, sampleRate);
    const auto at = [sampleRate] (double ms) { return static_cast<size_t> (ms * 0.001 * sampleRate); };
    const float peak = peakOf (out, 0, out.size());

    SECTION ("peak is loud but below 0 dBFS")
    {
        REQUIRE (peak > 0.5f);
        REQUIRE (peak < 1.0f);
    }

    SECTION ("starts from silence")
    {
        REQUIRE (std::abs (out[0]) < 0.01f);
    }

    SECTION ("decays below -60 dB by Decay + 30%")
    {
        const float tailPeak = peakOf (out, at (params.decayMs * 1.3), out.size());
        REQUIRE (toDb (tailPeak / peak) < -60.0);
    }

    SECTION ("tail fundamental is within 2 Hz of Tune")
    {
        const double freq = measureFrequency (out, at (200.0), at (250.0), sampleRate);
        REQUIRE_THAT (freq, Catch::Matchers::WithinAbs (params.tuneHz, 2.0));
    }

    SECTION ("voice goes idle after the tail")
    {
        REQUIRE_FALSE (voice.isActive());
    }
}

TEST_CASE ("Body starts without a jump")
{
    const double sampleRate = GENERATE (44100.0, 48000.0, 96000.0);
    CAPTURE (sampleRate);

    kicker::KickParams params;
    params.clickLevel = 0.0f; // the noise click is meant to be bright; check the body alone
    kicker::KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (params);
    voice.trigger (127);
    const auto out = renderKick (voice, 0.005, sampleRate);
    const auto attackEnd = static_cast<size_t> (0.0005 * sampleRate);

    // The body's steepest legitimate slope is right after the attack, at the top of the sweep.
    // The attack itself must be no steeper than that.
    REQUIRE (maxJump (out, 0, attackEnd) <= maxJump (out, attackEnd, out.size()));
}

TEST_CASE ("Retrigger while ringing does not click")
{
    const double sampleRate = GENERATE (44100.0, 96000.0);
    CAPTURE (sampleRate);

    kicker::KickParams params;
    params.clickLevel = 0.0f; // isolate the body so a discontinuity would stand out
    kicker::KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (params);
    voice.trigger (127);

    // Retrigger at 37 ms, where the body is still loud and mid-cycle.
    const auto first = renderKick (voice, 0.037, sampleRate);
    voice.trigger (127);
    const auto second = renderKick (voice, 0.01, sampleRate);

    std::vector<float> joined (first);
    joined.insert (joined.end(), second.begin(), second.end());
    const size_t join = first.size();

    // A fresh hit's steepest slope is the most a clean retrigger may produce.
    kicker::KickVoice fresh;
    fresh.prepare (sampleRate);
    fresh.setParams (params);
    fresh.trigger (127);
    const auto reference = renderKick (fresh, 0.01, sampleRate);

    REQUIRE (maxJump (joined, join - 5, joined.size()) <= 1.1f * maxJump (reference, 0, reference.size()));
}

TEST_CASE ("Velocity scales level by sensitivity")
{
    const auto peakForVelocity = [] (int velocity, float sensitivity)
    {
        kicker::KickParams params;
        params.velocitySensitivity = sensitivity;
        kicker::KickVoice voice;
        voice.prepare (48000.0);
        voice.setParams (params);
        voice.trigger (velocity);
        const auto out = renderKick (voice, 0.3, 48000.0);
        return peakOf (out, 0, out.size());
    };

    const float full = peakForVelocity (127, 0.7f);
    REQUIRE_THAT (peakForVelocity (0, 0.7f) / full, Catch::Matchers::WithinAbs (0.3, 0.001));
    REQUIRE_THAT (peakForVelocity (64, 0.0f) / full, Catch::Matchers::WithinAbs (1.0, 0.001));
}

TEST_CASE ("Every hit is identical")
{
    kicker::KickVoice voice;
    voice.prepare (48000.0);
    voice.trigger (100);
    const auto a = renderKick (voice, 0.5, 48000.0);
    voice.trigger (100);
    const auto b = renderKick (voice, 0.5, 48000.0);

    REQUIRE (a == b);
}

TEST_CASE ("All drive modes stay below 0 dBFS at full drive")
{
    const auto mode = GENERATE (kicker::DriveMode::soft, kicker::DriveMode::hard, kicker::DriveMode::fold);

    kicker::KickParams params;
    params.drive = 1.0f;
    params.clickLevel = 1.0f;
    params.driveMode = mode;
    kicker::KickVoice voice;
    voice.prepare (48000.0);
    voice.setParams (params);
    voice.trigger (127);
    const auto out = renderKick (voice, 0.5, 48000.0);

    REQUIRE (peakOf (out, 0, out.size()) < 1.0f);
}

TEST_CASE ("Changing Level mid-note is smoothed")
{
    constexpr double sampleRate = 48000.0;
    kicker::KickParams params;
    params.clickLevel = 0.0f;

    kicker::KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (params);
    voice.trigger (127);
    auto out = renderKick (voice, 0.1, sampleRate);
    const size_t change = out.size();

    params.levelDb = -24.0f;
    voice.setParams (params);
    const auto after = renderKick (voice, 0.02, sampleRate);
    out.insert (out.end(), after.begin(), after.end());

    // The fading level adds a little slope; an unsmoothed -24 dB step would jump ~40x the body's own slope.
    const float before = maxJump (out, change - 200, change);
    REQUIRE (maxJump (out, change, change + 20) <= 2.0f * before);
}

TEST_CASE ("Latched parameters apply from the next note")
{
    constexpr double sampleRate = 48000.0;
    kicker::KickParams params;
    kicker::KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (params);
    voice.trigger (127);
    const auto first = renderKick (voice, 0.01, sampleRate);

    params.tuneHz = 90.0f; // changed mid-note: the ringing hit keeps 55 Hz
    voice.setParams (params);
    auto rest = renderKick (voice, 0.3, sampleRate);
    std::vector<float> held (first);
    held.insert (held.end(), rest.begin(), rest.end());
    REQUIRE_THAT (measureFrequency (held, static_cast<size_t> (0.2 * sampleRate), static_cast<size_t> (0.25 * sampleRate), sampleRate),
                  Catch::Matchers::WithinAbs (55.0, 2.0));

    voice.trigger (127);
    const auto next = renderKick (voice, 0.3, sampleRate);
    REQUIRE_THAT (measureFrequency (next, static_cast<size_t> (0.2 * sampleRate), static_cast<size_t> (0.25 * sampleRate), sampleRate),
                  Catch::Matchers::WithinAbs (90.0, 2.0));
}
