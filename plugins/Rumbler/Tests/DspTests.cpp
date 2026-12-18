#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <numbers>
#include <random>

#include "TestHelpers.h"
#include "dsp/Envelopes.h"
#include "dsp/Filters.h"
#include "dsp/Layers.h"
#include "dsp/Oscillator.h"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using namespace rumbler;

namespace
{
std::vector<float> oscillate (Waveform waveform, double hz, int numSamples, float pulseWidth = 0.5f)
{
    Oscillator osc;
    osc.prepare (testing::sampleRate);
    osc.setFrequency (hz);
    std::vector<float> out (static_cast<size_t> (numSamples));
    for (auto& x : out)
        x = osc.next (waveform, pulseWidth);
    return out;
}

double mean (const std::vector<float>& signal)
{
    double sum = 0.0;
    for (const auto x : signal)
        sum += x;
    return sum / static_cast<double> (signal.size());
}

// White noise and a full-scale saw, for driving filters as hard as a patch can.
std::vector<float> harshInput (int numSamples)
{
    std::mt19937 random (7);
    std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
    auto saw = oscillate (Waveform::saw, 55.0, numSamples);
    for (auto& x : saw)
        x = 0.5f * x + 0.5f * noise (random);
    return saw;
}
}

TEST_CASE ("MIDI notes convert to Hz with A4 at 440 Hz")
{
    CHECK_THAT (noteToHz (69.0), WithinAbs (440.0, 1e-9));
    CHECK_THAT (noteToHz (57.0), WithinAbs (220.0, 1e-9));
    CHECK_THAT (noteToHz (36.0), WithinRel (65.406, 1e-4));
}

TEST_CASE ("Every waveform stays in range, has no DC and plays at its frequency")
{
    for (const auto waveform : { Waveform::saw, Waveform::square, Waveform::pulse, Waveform::triangle })
    {
        CAPTURE (static_cast<int> (waveform));
        const auto signal = oscillate (waveform, 110.0, 48000, 0.2f);
        CHECK (testing::peak (signal) <= 1.6f);
        CHECK (std::abs (mean (signal)) < 0.01);
        CHECK_THAT (testing::frequencyOf (signal), WithinAbs (110.0, 2.0));
    }
}

TEST_CASE ("PolyBLEP softens the saw's reset, so a high note aliases far less than a naive saw")
{
    // A naive saw jumps by 2 in one sample; the band-limited one spreads it over two.
    const auto signal = oscillate (Waveform::saw, 3000.0, 4800);
    float largestStep = 0.0f;
    for (size_t i = 1; i < signal.size(); ++i)
        largestStep = std::max (largestStep, std::abs (signal[i] - signal[i - 1]));
    CHECK (largestStep < 1.6f);
}

TEST_CASE ("Pulse width moves the duty cycle between 5 and 95 %")
{
    const auto narrow = oscillate (Waveform::pulse, 100.0, 48000, 0.05f);
    const auto high = std::count_if (narrow.begin(), narrow.end(), [] (float x) { return x > 0.5f; });
    CHECK_THAT (static_cast<double> (high) / 48000.0, WithinAbs (0.05, 0.01));

    // Out-of-range widths are clamped.
    const auto clamped = oscillate (Waveform::pulse, 100.0, 48000, 0.0f);
    const auto clampedHigh = std::count_if (clamped.begin(), clamped.end(), [] (float x) { return x > 0.5f; });
    CHECK_THAT (static_cast<double> (clampedHigh) / 48000.0, WithinAbs (0.05, 0.01));
}

TEST_CASE ("The ladder lowpass passes low notes and cuts high ones, 24 dB per octave")
{
    auto response = [] (double hz)
    {
        LadderFilter filter;
        filter.prepare (testing::sampleRate);
        filter.setParams (500.0f, 0.0f);
        std::vector<float> out (48000);
        for (size_t i = 0; i < out.size(); ++i)
            out[i] = filter.process (0.1f * static_cast<float> (std::sin (2.0 * std::numbers::pi * hz * static_cast<double> (i) / testing::sampleRate)));
        return testing::rms (std::vector<float> (out.begin() + 24000, out.end())) / (0.1f / std::sqrt (2.0f));
    };

    CHECK (response (50.0) > 0.8f);
    const float octaveUp = response (2000.0);
    const float twoOctavesUp = response (4000.0);
    CHECK (octaveUp < 0.1f);
    CHECK (twoOctavesUp / octaveUp < 0.1f); // about -24 dB from one octave to the next
}

TEST_CASE ("The ladder stays stable at maximum resonance and never self-oscillates")
{
    for (const float cutoff : { 20.0f, 300.0f, 5000.0f, 20000.0f })
    {
        CAPTURE (cutoff);
        LadderFilter filter;
        filter.prepare (testing::sampleRate);
        filter.setParams (cutoff, 1.0f);

        std::vector<float> out;
        for (const auto x : harshInput (96000))
            out.push_back (filter.process (x));
        CHECK (testing::allClean (out));
        CHECK (testing::peak (out) < 4.0f);

        // After the input stops, the ring dies away instead of sustaining.
        std::vector<float> tail;
        for (int i = 0; i < 96000; ++i)
            tail.push_back (filter.process (0.0f));
        CHECK (testing::peak (std::vector<float> (tail.end() - 4800, tail.end())) < 1.0e-3f);
    }
}

TEST_CASE ("The multimode filter is stable in every mode at maximum resonance and extreme cutoffs")
{
    for (const auto mode : { FilterMode::lp12, FilterMode::lp24, FilterMode::bandPass, FilterMode::highPass })
        for (const float cutoff : { 20.0f, 1000.0f, 18000.0f })
        {
            CAPTURE (static_cast<int> (mode), cutoff);
            MultimodeFilter filter;
            filter.prepare (testing::sampleRate);
            filter.setParams (mode, cutoff, 1.0f);
            std::vector<float> out;
            for (const auto x : harshInput (48000))
                out.push_back (filter.process (x));
            CHECK (testing::allClean (out));
            CHECK (testing::peak (out) < 30.0f);
        }
}

TEST_CASE ("The multimode filter's modes pass what their names say")
{
    auto settle = [] (FilterMode mode, float input)
    {
        MultimodeFilter filter;
        filter.prepare (testing::sampleRate);
        filter.setParams (mode, 1000.0f, 0.0f);
        float y = 0.0f;
        for (int i = 0; i < 48000; ++i)
            y = filter.process (input);
        return y;
    };

    // A constant input is DC: lowpasses pass it, bandpass and highpass remove it.
    CHECK_THAT (settle (FilterMode::lp12, 1.0f), WithinAbs (1.0, 1e-3));
    CHECK_THAT (settle (FilterMode::lp24, 1.0f), WithinAbs (1.0, 1e-3));
    CHECK_THAT (settle (FilterMode::bandPass, 1.0f), WithinAbs (0.0, 1e-3));
    CHECK_THAT (settle (FilterMode::highPass, 1.0f), WithinAbs (0.0, 1e-3));
}

TEST_CASE ("Resonance maps to Q from no peak up to the maximum")
{
    CHECK_THAT (resonanceToQ (0.0f), WithinAbs (0.7071, 1e-4));
    CHECK_THAT (resonanceToQ (1.0f), WithinAbs (MultimodeFilter::maxQ, 1e-3));
    CHECK_THAT (resonanceToQ (5.0f), WithinAbs (MultimodeFilter::maxQ, 1e-3));
}

TEST_CASE ("ADSR: attack reaches full level on time, decays to sustain, releases to idle")
{
    Adsr env;
    env.prepare (testing::sampleRate);
    env.setParams ({ 10.0f, 100.0f, 0.5f, 100.0f });
    env.noteOn();

    for (int i = 0; i < testing::samplesFor (10.0) - 1; ++i)
        env.next();
    CHECK (env.getValue() < 1.0f);
    env.next();
    CHECK (juce::exactlyEqual (env.getValue(), 1.0f));

    for (int i = 0; i < testing::samplesFor (100.0); ++i)
        env.next();
    CHECK_THAT (env.getValue(), WithinAbs (0.5, 0.001));

    // Sustain holds while the note does.
    for (int i = 0; i < testing::samplesFor (500.0); ++i)
        env.next();
    CHECK_THAT (env.getValue(), WithinAbs (0.5, 1e-4));

    env.noteOff();
    for (int i = 0; i < testing::samplesFor (100.0); ++i)
        env.next();
    CHECK (env.getValue() < 0.5f * 0.0011f);
    for (int i = 0; i < testing::samplesFor (200.0) && env.isActive(); ++i)
        env.next();
    CHECK_FALSE (env.isActive());
    CHECK (juce::exactlyEqual (env.getValue(), 0.0f));
}

TEST_CASE ("ADSR retrigger starts the attack from the current level, without a jump")
{
    Adsr env;
    env.prepare (testing::sampleRate);
    env.setParams ({ 50.0f, 100.0f, 0.3f, 500.0f });
    env.noteOn();
    for (int i = 0; i < testing::samplesFor (300.0); ++i)
        env.next();
    env.noteOff();
    for (int i = 0; i < testing::samplesFor (20.0); ++i)
        env.next();

    const float before = env.getValue();
    env.noteOn();
    const float after = env.next();
    CHECK (after > before);
    CHECK (after - before < 0.001f);
}

TEST_CASE ("A zero-sustain ADSR goes idle on its own, like the Squelch amp")
{
    Adsr env;
    env.prepare (testing::sampleRate);
    env.setParams ({ 3.0f, 100.0f, 0.0f, 8.0f });
    env.noteOn();
    for (int i = 0; i < testing::samplesFor (300.0) && env.isActive(); ++i)
        env.next();
    CHECK_FALSE (env.isActive());
}

TEST_CASE ("Decay envelope falls 60 dB over its time")
{
    DecayEnvelope env;
    env.prepare (testing::sampleRate);
    env.setDecayMs (200.0f);
    env.trigger();
    CHECK (juce::exactlyEqual (env.next(), 1.0f));
    for (int i = 1; i < testing::samplesFor (200.0); ++i)
        env.next();
    CHECK_THAT (env.getValue(), WithinAbs (0.001, 0.0001));

    // It snaps to zero rather than decaying into denormals.
    for (int i = 0; i < testing::samplesFor (2000.0); ++i)
        env.next();
    CHECK (juce::exactlyEqual (env.getValue(), 0.0f));
}

TEST_CASE ("Sub saturation keeps full scale at full scale and adds harmonics as Drive rises")
{
    for (const float drive : { 0.0f, 0.5f, 1.0f })
    {
        CHECK_THAT (subSaturate (1.0f, drive), WithinAbs (1.0, 1e-6));
        CHECK_THAT (subSaturate (-1.0f, drive), WithinAbs (-1.0, 1e-6));
        CHECK (juce::exactlyEqual (subSaturate (0.0f, drive), 0.0f));
    }
    // Harder drive lifts quieter parts of the wave towards full scale.
    CHECK (subSaturate (0.3f, 1.0f) > subSaturate (0.3f, 0.0f));
}

TEST_CASE ("Sub Drive at zero leaves the wave untouched")
{
    for (const float x : { -1.0f, -0.7f, -0.3f, 0.0f, 0.3f, 0.5f, 1.0f })
        CHECK (juce::exactlyEqual (subSaturate (x, 0.0f), x));

    // A touch of drive is still close to clean, and the curve bends further as Drive rises.
    CHECK_THAT (subSaturate (0.3f, 0.01f), WithinAbs (0.3, 0.001));
    float previous = 0.3f;
    for (const float drive : { 0.1f, 0.25f, 0.5f, 0.75f, 1.0f })
    {
        const float y = subSaturate (0.3f, drive);
        CHECK (y > previous);
        previous = y;
    }
}

TEST_CASE ("releaseLengthMs matches how long a release really runs")
{
    for (const float releaseMs : { 5.0f, 150.0f, 5000.0f })
    {
        CAPTURE (releaseMs);
        Adsr env;
        env.prepare (testing::sampleRate);
        env.setParams ({ 0.5f, 5.0f, 1.0f, releaseMs });
        env.noteOn();
        for (int i = 0; i < testing::samplesFor (10.0); ++i)
            env.next();
        env.noteOff();

        int samples = 0;
        while (env.isActive())
        {
            env.next();
            ++samples;
        }
        const double measuredMs = samples * 1000.0 / testing::sampleRate;
        CHECK_THAT (measuredMs, WithinRel (static_cast<double> (releaseLengthMs (releaseMs)), 0.001));
    }
}
