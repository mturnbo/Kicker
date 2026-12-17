#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Onsets.h"

namespace
{
enum class Hit
{
    click,
    kick,
    snare,
    hat
};

// Adds a drum-like hit at a time: a decaying noise burst (click, snare, hat) or a decaying low sine (kick).
void addHit (juce::AudioBuffer<float>& audio, double rate, double time, Hit kind, float level, juce::Random& random)
{
    const auto start = static_cast<int> (std::llround (time * rate));
    const double decay = kind == Hit::hat ? 0.015 : kind == Hit::kick ? 0.12 : 0.05;
    const auto length = juce::jmin (audio.getNumSamples() - start, static_cast<int> (decay * 6.0 * rate));
    for (int i = 0; i < length; ++i)
    {
        const double t = i / rate;
        const double envelope = std::exp (-t / decay) * juce::jmin (1.0, t / 0.001); // 1 ms attack
        double value = 0.0;
        if (kind == Hit::kick)
            value = std::sin (juce::MathConstants<double>::twoPi * (55.0 + 80.0 * std::exp (-t / 0.02)) * t);
        else if (kind == Hit::snare)
            value = 0.6 * (random.nextFloat() * 2.0f - 1.0f) + 0.4 * std::sin (juce::MathConstants<double>::twoPi * 190.0 * t);
        else
            value = random.nextFloat() * 2.0f - 1.0f;
        for (int channel = 0; channel < audio.getNumChannels(); ++channel)
            audio.addSample (channel, start + i, static_cast<float> (level * envelope * value));
    }
}

juce::AudioBuffer<float> silence (int channels, double seconds, double rate, float noiseLevel, juce::Random& random)
{
    juce::AudioBuffer<float> audio (channels, static_cast<int> (seconds * rate));
    for (int channel = 0; channel < channels; ++channel)
        for (int i = 0; i < audio.getNumSamples(); ++i)
            audio.setSample (channel, i, noiseLevel * (random.nextFloat() * 2.0f - 1.0f));
    return audio;
}

juce::String list (const std::vector<double>& onsets)
{
    juce::StringArray texts;
    for (const auto onset : onsets)
        texts.add (juce::String (onset, 4));
    return texts.joinIntoString (", ");
}

void checkOnsets (const std::vector<double>& found, const std::vector<double>& expected)
{
    INFO ("found " << found.size() << " onsets: " << list (found));
    REQUIRE (found.size() == expected.size());
    for (size_t i = 0; i < expected.size(); ++i)
    {
        INFO ("onset " << i << " at " << found[i] << " s, expected " << expected[i] << " s");
        CHECK (std::abs (found[i] - expected[i]) <= 0.005);
    }
}
}

TEST_CASE ("Onsets are found at clicks of different levels, to within 5 ms")
{
    juce::Random random (1);
    const double rate = 44100.0;
    auto audio = silence (1, 1.6, rate, 0.001f, random);
    const std::vector<double> times { 0.05, 0.31, 0.5, 0.77, 1.0, 1.4 };
    const float levels[] = { 0.9f, 0.3f, 0.6f, 0.15f, 0.8f, 0.4f };
    for (size_t i = 0; i < times.size(); ++i)
        addHit (audio, rate, times[i], Hit::click, levels[i], random);

    checkOnsets (chopper::detectOnsets (audio, rate), times);
}

TEST_CASE ("Onsets are found on every hit of a drum loop, at any sample rate")
{
    const double rate = GENERATE (44100.0, 48000.0, 96000.0);
    const int channels = GENERATE (1, 2);
    juce::Random random (7);
    auto audio = silence (channels, 2.1, rate, 0.0005f, random);

    // Eighth notes at 120 BPM: kick, hat, snare, hat, ... with the kick starting at 0.
    std::vector<double> times;
    for (int step = 0; step < 8; ++step)
    {
        const double time = step * 0.25;
        const auto kind = step % 4 == 0 ? Hit::kick : step % 4 == 2 ? Hit::snare : Hit::hat;
        addHit (audio, rate, time, kind, kind == Hit::hat ? 0.25f : 0.8f, random);
        times.push_back (time);
    }

    INFO ("rate " << rate << ", channels " << channels);
    checkOnsets (chopper::detectOnsets (audio, rate), times);
}

TEST_CASE ("Hits closer than the minimum gap count as one")
{
    juce::Random random (3);
    const double rate = 44100.0;
    auto audio = silence (1, 1.0, rate, 0.0f, random);
    addHit (audio, rate, 0.2, Hit::click, 0.8f, random);
    addHit (audio, rate, 0.22, Hit::click, 0.8f, random);
    addHit (audio, rate, 0.6, Hit::click, 0.8f, random);

    const auto onsets = chopper::detectOnsets (audio, rate);
    REQUIRE (onsets.size() == 2);
    CHECK (std::abs (onsets[0] - 0.2) <= 0.005);
    CHECK (std::abs (onsets[1] - 0.6) <= 0.005);
}

TEST_CASE ("Silence and a steady tone have no onsets after the start")
{
    juce::Random random (5);
    const double rate = 44100.0;

    CHECK (chopper::detectOnsets (silence (2, 1.0, rate, 0.0f, random), rate).empty());
    CHECK (chopper::detectOnsets (silence (1, 1.0, rate, 0.00005f, random), rate).empty());
    CHECK (chopper::detectOnsets (juce::AudioBuffer<float> (1, 0), rate).empty());

    juce::AudioBuffer<float> tone (1, static_cast<int> (2.0 * rate));
    for (int i = 0; i < tone.getNumSamples(); ++i)
        tone.setSample (0, i, static_cast<float> (0.5 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / rate)));
    const auto onsets = chopper::detectOnsets (tone, rate);
    INFO ("found " << list (onsets));
    for (const auto onset : onsets)
        CHECK (onset < 0.03); // only where the tone starts, if anywhere
}
