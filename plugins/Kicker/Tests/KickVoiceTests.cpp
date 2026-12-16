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

// Time of the last sample within 1 dB of the hit's peak.
double timeAboveMinus1Db (const std::vector<float>& x, double sampleRate)
{
    const float threshold = peakOf (x, 0, x.size()) * std::pow (10.0f, -1.0f / 20.0f);
    size_t last = 0;
    for (size_t i = 0; i < x.size(); ++i)
        if (std::abs (x[i]) >= threshold)
            last = i;
    return 1000.0 * static_cast<double> (last) / sampleRate;
}

std::vector<float> renderWithHold (float holdMs, double sampleRate)
{
    kicker::KickParams params;
    params.holdMs = holdMs;
    params.clickLevel = 0.0f; // body only, so the peak is the body's
    return kicker::renderKick (params, sampleRate, static_cast<int> (0.6 * sampleRate));
}
}

namespace
{
kicker::KickParams tailTestParams (float tailLevel, float tailDecayMs)
{
    kicker::KickParams params;
    params.clickLevel = 0.0f;
    params.drive = 0.0f;
    params.driveMode = kicker::DriveMode::hard; // linear below clipping, so levels read directly
    params.tailLevel = tailLevel;
    params.tailDecayMs = tailDecayMs;
    return params;
}

// Time of the last sample within 60 dB of the hit's peak.
double timeToMinus60Db (const std::vector<float>& x, double sampleRate)
{
    const float threshold = peakOf (x, 0, x.size()) * 0.001f;
    size_t last = 0;
    for (size_t i = 0; i < x.size(); ++i)
        if (std::abs (x[i]) >= threshold)
            last = i;
    return 1000.0 * static_cast<double> (last) / sampleRate;
}
}

TEST_CASE ("Tail off renders exactly as before, whatever Tail Decay is set to")
{
    const kicker::KickParams plain;
    REQUIRE (plain.tailLevel == 0.0f);
    kicker::KickParams other = plain;
    other.tailDecayMs = 2500.0f;
    CHECK (kicker::renderKick (plain, 48000.0, 48000) == kicker::renderKick (other, 48000.0, 48000));
}

TEST_CASE ("Tail takes over at its level without a step")
{
    constexpr double sampleRate = 48000.0;
    const auto off = kicker::renderKick (tailTestParams (0.0f, 1500.0f), sampleRate, 48000);
    const auto on = kicker::renderKick (tailTestParams (0.1f, 1500.0f), sampleRate, 48000);

    // -20 dB is reached 20/60 of the way through the 280 ms Decay. Until then the two are the same sound.
    const auto switchSample = static_cast<size_t> (280.0 / 3.0 * sampleRate / 1000.0);
    CHECK (std::equal (on.begin(), on.begin() + static_cast<std::ptrdiff_t> (switchSample - 48), off.begin()));

    // Around the switch, no sample-to-sample jump is bigger than in the 10 ms just before it.
    const auto ms = static_cast<size_t> (sampleRate / 1000.0);
    const float before = maxJump (on, switchSample - 12 * ms, switchSample - 2 * ms);
    const float across = maxJump (on, switchSample - 2 * ms, switchSample + 2 * ms);
    CHECK (across <= before * 1.01f);

    // The level at the switch is the Tail level: -20 dB below the full-level body (0.891 after the output trim).
    const auto periodWindow = 20 * ms; // > one 55 Hz cycle
    const double atSwitch = toDb (peakOf (on, switchSample - periodWindow / 2, switchSample + periodWindow / 2));
    CHECK_THAT (atSwitch - toDb (0.891f), Catch::Matchers::WithinAbs (-20.0, 1.5));
}

TEST_CASE ("Tail lengthens the time to -60 dB as set")
{
    constexpr double sampleRate = 48000.0;
    const auto length = [] (const kicker::KickParams& p)
    { return timeToMinus60Db (kicker::renderKick (p, sampleRate, static_cast<int> (4.0 * sampleRate)), sampleRate); };

    const auto off = tailTestParams (0.0f, 1500.0f);
    CHECK_THAT (length (off), Catch::Matchers::WithinAbs (kicker::envelopeLengthMs (off), 20.0));
    CHECK_THAT (kicker::envelopeLengthMs (off), Catch::Matchers::WithinAbs (280.0, 1.0e-3));

    struct Case { float level, tailDecayMs; double expectedMs; };
    const auto c = GENERATE (Case { 0.1f, 1500.0f, 280.0 / 3.0 + 1000.0 },  // -20 dB, then 40 dB over 1500 ms
                             Case { 0.5f, 3000.0f, 28.1 + 2699.0 },          // -6 dB, then 54 dB over 3000 ms
                             Case { 1.0f, 900.0f, 900.0 });                   // all tail
    CAPTURE (c.level, c.tailDecayMs);
    const auto on = tailTestParams (c.level, c.tailDecayMs);
    CHECK_THAT (kicker::envelopeLengthMs (on), Catch::Matchers::WithinAbs (c.expectedMs, 1.0));
    CHECK_THAT (length (on), Catch::Matchers::WithinAbs (c.expectedMs, 25.0));
}

TEST_CASE ("A Tail level at or below -60 dB doesn't shorten the -60 dB time")
{
    // The body reaches -60 dB at Hold + Decay, before a tail that low ever takes over.
    for (const float level : { 0.0001f, 0.001f })
    {
        CAPTURE (level);
        auto p = tailTestParams (level, 3000.0f);
        p.decayMs = 1500.0f;
        CHECK_THAT (kicker::envelopeLengthMs (p), Catch::Matchers::WithinAbs (1500.0, 1.0e-2));
        p.holdMs = 50.0f;
        CHECK_THAT (kicker::envelopeLengthMs (p), Catch::Matchers::WithinAbs (1550.0, 1.0e-2));
    }
    // Just above -60 dB the tail adds a little.
    auto p = tailTestParams (0.0011f, 3000.0f);
    p.decayMs = 1500.0f;
    CHECK (kicker::envelopeLengthMs (p) > 1500.0f);
}

TEST_CASE ("A Tail Decay shorter than Decay doesn't speed the kick up")
{
    auto shortTail = tailTestParams (0.1f, 100.0f);
    shortTail.decayMs = 1000.0f;
    auto noTail = shortTail;
    noTail.tailLevel = 0.0f;
    CHECK_THAT (kicker::envelopeLengthMs (shortTail), Catch::Matchers::WithinAbs (kicker::envelopeLengthMs (noTail), 1.0e-2));

    const auto a = kicker::renderKick (shortTail, 48000.0, 48000);
    const auto b = kicker::renderKick (noTail, 48000.0, 48000);
    float diff = 0.0f;
    for (size_t i = 0; i < a.size(); ++i)
        diff = std::max (diff, std::abs (a[i] - b[i]));
    CHECK (diff < 1.0e-4f);
}

TEST_CASE ("A long tail still releases the voice")
{
    constexpr double sampleRate = 48000.0;
    kicker::KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (tailTestParams (0.5f, 3000.0f)); // -100 dB after about 4.7 s
    voice.trigger (127);

    std::vector<float> block (4800);
    for (int i = 0; i < 30; ++i) // 3 s
        voice.render (block.data(), static_cast<int> (block.size()));
    CHECK (voice.isActive());

    for (int i = 0; i < 30; ++i) // to 6 s
        voice.render (block.data(), static_cast<int> (block.size()));
    CHECK_FALSE (voice.isActive());
}

TEST_CASE ("Hold 0 renders exactly like the default kick")
{
    kicker::KickParams params;
    REQUIRE (params.holdMs == 0.0f);
    kicker::KickParams explicitZero = params;
    explicitZero.holdMs = 0.0f;
    CHECK (kicker::renderKick (params, 48000.0, 24000) == kicker::renderKick (explicitZero, 48000.0, 24000));
}

TEST_CASE ("Hold keeps the kick near full level for about the hold time")
{
    constexpr double sampleRate = 48000.0;
    const double base = timeAboveMinus1Db (renderWithHold (0.0f, sampleRate), sampleRate);
    const auto holdMs = GENERATE (25.0f, 100.0f, 200.0f);
    CAPTURE (holdMs, base);

    const double held = timeAboveMinus1Db (renderWithHold (holdMs, sampleRate), sampleRate);
    // One body cycle at the settled 55 Hz is ~18 ms, so peaks are only that finely resolved.
    CHECK_THAT (held - base, Catch::Matchers::WithinAbs (holdMs, 20.0));
}

TEST_CASE ("Hold leaves the pitch sweep and the start of the hit unchanged")
{
    constexpr double sampleRate = 48000.0;
    const auto plain = renderWithHold (0.0f, sampleRate);
    const auto held = renderWithHold (100.0f, sampleRate);

    // Same zero crossings (the pitch) throughout the sweep, and the attack starts the same way.
    const auto sweepEnd = static_cast<size_t> (0.09 * sampleRate);
    CHECK_THAT (measureFrequency (held, 1, sweepEnd, sampleRate),
                Catch::Matchers::WithinRel (measureFrequency (plain, 1, sweepEnd, sampleRate), 1.0e-6));
    CHECK_THAT (held[10], Catch::Matchers::WithinRel (plain[10], 1.0e-2f));

    // Then the held kick decays later: by 300 ms it is well above the plain one.
    const auto at300 = static_cast<size_t> (0.3 * sampleRate);
    const auto window = static_cast<size_t> (0.02 * sampleRate);
    CHECK (toDb (peakOf (held, at300, at300 + window)) - toDb (peakOf (plain, at300, at300 + window)) > 15.0);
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

TEST_CASE ("hitLengthMs matches when the voice actually goes silent")
{
    constexpr double sampleRate = 48000.0;
    struct Case { float holdMs, decayMs, tailLevel, tailDecayMs; };
    const auto c = GENERATE (Case { 0.0f, 280.0f, 0.0f, 600.0f },
                             Case { 200.0f, 1500.0f, 0.0f, 600.0f },
                             Case { 200.0f, 1500.0f, 1.0f, 3000.0f },
                             Case { 50.0f, 400.0f, 0.1f, 2000.0f });
    CAPTURE (c.holdMs, c.decayMs, c.tailLevel, c.tailDecayMs);

    kicker::KickParams p;
    p.holdMs = c.holdMs;
    p.decayMs = c.decayMs;
    p.tailLevel = c.tailLevel;
    p.tailDecayMs = c.tailDecayMs;

    kicker::KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (p);
    voice.trigger (127);
    int samples = 0;
    while (voice.isActive() && samples < static_cast<int> (10.0 * sampleRate))
    {
        voice.renderSample();
        ++samples;
    }
    CHECK_THAT (1000.0 * samples / sampleRate, Catch::Matchers::WithinAbs (kicker::hitLengthMs (p), 1.0));
}

TEST_CASE ("ampEnvelopeDb follows Hold, Decay and the tail as the voice does")
{
    using Catch::Matchers::WithinAbs;
    kicker::KickParams p;
    p.holdMs = 20.0f;
    p.decayMs = 300.0f;
    p.tailLevel = 0.0f;

    CHECK_THAT (kicker::ampEnvelopeDb (p, 0.0f), WithinAbs (0.0, 1.0e-6));
    CHECK_THAT (kicker::ampEnvelopeDb (p, 20.0f), WithinAbs (0.0, 1.0e-6));         // end of Hold
    CHECK_THAT (kicker::ampEnvelopeDb (p, 170.0f), WithinAbs (-30.0, 1.0e-3));      // half of Decay
    CHECK_THAT (kicker::ampEnvelopeDb (p, kicker::envelopeLengthMs (p)), WithinAbs (-60.0, 1.0e-3));
    CHECK (kicker::tailTakeoverMs (p) < 0.0f);

    // Tail at 10 % (-20 dB) takes over 100 ms into the decay and falls at Tail Decay.
    p.tailLevel = 0.1f;
    p.tailDecayMs = 1200.0f;
    CHECK_THAT (kicker::tailTakeoverMs (p), WithinAbs (120.0, 1.0e-3));
    CHECK_THAT (kicker::ampEnvelopeDb (p, 120.0f), WithinAbs (-20.0, 1.0e-3));
    CHECK_THAT (kicker::ampEnvelopeDb (p, 120.0f + 600.0f), WithinAbs (-50.0, 1.0e-3));
    CHECK_THAT (kicker::ampEnvelopeDb (p, kicker::envelopeLengthMs (p)), WithinAbs (-60.0, 1.0e-2));

    // Before the takeover the tail changes nothing.
    auto off = p;
    off.tailLevel = 0.0f;
    for (float t = 0.0f; t <= 120.0f; t += 5.0f)
        CHECK_THAT (kicker::ampEnvelopeDb (p, t), WithinAbs (kicker::ampEnvelopeDb (off, t), 1.0e-4));

    // A tail Decay shorter than Decay falls at Decay instead.
    p.tailDecayMs = 50.0f;
    CHECK_THAT (kicker::ampEnvelopeDb (p, 120.0f + 150.0f), WithinAbs (-50.0, 1.0e-3));
}

TEST_CASE ("ampEnvelopeDb matches the rendered body's level")
{
    // With no click or sweep and a linear shaper (Hard, no drive, below clipping), the output is the
    // body times the envelope, so the body's peak level divided by the envelope stays constant.
    kicker::KickParams p;
    p.clickLevel = 0.0f;
    p.sweepSemitones = 0.0f;
    p.drive = 0.0f;
    p.driveMode = kicker::DriveMode::hard;
    p.toneHz = 20000.0f;
    p.holdMs = 30.0f;
    p.decayMs = 200.0f;
    p.tailLevel = 0.05f;
    p.tailDecayMs = 800.0f;

    const double sampleRate = 48000.0;
    const auto signal = kicker::renderKick (p, sampleRate, static_cast<int> (sampleRate));
    const auto normalisedPeakDb = [&] (float startMs, float lengthMs)
    {
        float peak = 0.0f;
        for (auto i = static_cast<size_t> (startMs * 48.0f); i < static_cast<size_t> ((startMs + lengthMs) * 48.0f); ++i)
        {
            const float envelope = std::pow (10.0f, kicker::ampEnvelopeDb (p, static_cast<float> (i) / 48.0f) / 20.0f);
            peak = std::max (peak, std::abs (signal[i]) / envelope);
        }
        return 20.0f * std::log10 (peak);
    };

    const float reference = normalisedPeakDb (1.0f, 25.0f); // inside Hold
    for (float startMs : { 100.0f, 200.0f, 400.0f, 700.0f })
    {
        CAPTURE (startMs);
        CHECK_THAT (normalisedPeakDb (startMs, 25.0f), Catch::Matchers::WithinAbs (reference, 0.5));
    }
}
