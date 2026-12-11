#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

#include "PluginProcessor.h"

namespace
{
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

void setParameter (KickerAudioProcessor& processor, const char* id, float plainValue)
{
    auto* parameter = processor.state.getParameter (id);
    REQUIRE (parameter != nullptr);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (plainValue));
}

float getParameter (KickerAudioProcessor& processor, const char* id)
{
    return processor.state.getRawParameterValue (id)->load();
}

// Plays one note at sample 0 and returns the left channel.
std::vector<float> renderNote (KickerAudioProcessor& processor, double sampleRate, double seconds)
{
    constexpr int blockSize = 256;
    processor.prepareToPlay (sampleRate, blockSize);

    std::vector<float> out;
    juce::AudioBuffer<float> buffer (2, blockSize);
    const auto totalBlocks = static_cast<int> (seconds * sampleRate / blockSize);

    for (int block = 0; block < totalBlocks; ++block)
    {
        juce::MidiBuffer midi;
        if (block == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 36, static_cast<juce::uint8> (127)), 0);

        processor.processBlock (buffer, midi);
        out.insert (out.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + blockSize);
    }

    return out;
}

double tailFrequency (const std::vector<float>& x, double sampleRate)
{
    const auto begin = static_cast<size_t> (0.2 * sampleRate);
    const auto end = static_cast<size_t> (0.25 * sampleRate);
    std::vector<double> crossings;
    for (size_t i = begin + 1; i < end; ++i)
        if (x[i - 1] <= 0.0f && x[i] > 0.0f)
            crossings.push_back (static_cast<double> (i - 1) + x[i - 1] / (x[i - 1] - x[i]));

    if (crossings.size() < 2)
        return 0.0;
    return sampleRate * static_cast<double> (crossings.size() - 1) / (crossings.back() - crossings.front());
}
}

TEST_CASE ("Parameter defaults match KickParams")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    const kicker::KickParams defaults;

    REQUIRE (processor.getParameters().size() == 13);

    CHECK_THAT (getParameter (processor, kicker::paramIds::tune), WithinRel (defaults.tuneHz, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::shape), WithinAbs (defaults.shape * 100.0f, 1.0e-4));
    CHECK_THAT (getParameter (processor, kicker::paramIds::decay), WithinRel (defaults.decayMs, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::sweep), WithinRel (defaults.sweepSemitones, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::sweepTime), WithinRel (defaults.sweepTimeMs, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::clickLevel), WithinRel (defaults.clickLevel * 100.0f, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::clickTone), WithinRel (defaults.clickToneHz, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::clickLength), WithinRel (defaults.clickLengthMs, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::drive), WithinRel (defaults.drive * 100.0f, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::driveMode), WithinAbs (static_cast<float> (defaults.driveMode), 0.0));
    CHECK_THAT (getParameter (processor, kicker::paramIds::tone), WithinRel (defaults.toneHz, 1.0e-4f));
    CHECK_THAT (getParameter (processor, kicker::paramIds::level), WithinAbs (defaults.levelDb, 1.0e-4));
    CHECK_THAT (getParameter (processor, kicker::paramIds::velSens), WithinRel (defaults.velocitySensitivity * 100.0f, 1.0e-4f));

    // Host default (normalised) must round-trip to the same plain value.
    for (auto* parameter : processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        REQUIRE (ranged != nullptr);
        CAPTURE (ranged->getParameterID());
        CHECK_THAT (ranged->getValue(), WithinAbs (ranged->getDefaultValue(), 1.0e-6));
    }
}

TEST_CASE ("Parameter text is readable and parses back")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;

    const auto textFor = [&processor] (const char* id)
    {
        auto* parameter = processor.state.getParameter (id);
        return parameter->getText (parameter->getValue(), 32);
    };

    CHECK (textFor (kicker::paramIds::tune) == "55.0 Hz");
    CHECK (textFor (kicker::paramIds::decay) == "280 ms");
    CHECK (textFor (kicker::paramIds::sweep) == "36.0 st");
    CHECK (textFor (kicker::paramIds::clickTone) == "5.00 kHz");
    CHECK (textFor (kicker::paramIds::clickLength) == "8.0 ms");
    CHECK (textFor (kicker::paramIds::drive) == "30 %");
    CHECK (textFor (kicker::paramIds::driveMode) == "Soft");
    CHECK (textFor (kicker::paramIds::level) == "0.0 dB");

    auto* clickTone = processor.state.getParameter (kicker::paramIds::clickTone);
    CHECK_THAT (clickTone->convertFrom0to1 (clickTone->getValueForText ("3.5 kHz")), WithinRel (3500.0f, 1.0e-3f));
    CHECK_THAT (clickTone->convertFrom0to1 (clickTone->getValueForText ("2500")), WithinRel (2500.0f, 1.0e-3f));
}

TEST_CASE ("State round-trips through save and load")
{
    juce::ScopedJuceInitialiser_GUI juce;

    KickerAudioProcessor original;
    setParameter (original, kicker::paramIds::tune, 47.0f);
    setParameter (original, kicker::paramIds::shape, 40.0f);
    setParameter (original, kicker::paramIds::decay, 650.0f);
    setParameter (original, kicker::paramIds::sweep, 20.0f);
    setParameter (original, kicker::paramIds::sweepTime, 90.0f);
    setParameter (original, kicker::paramIds::clickLevel, 10.0f);
    setParameter (original, kicker::paramIds::clickTone, 2500.0f);
    setParameter (original, kicker::paramIds::clickLength, 3.0f);
    setParameter (original, kicker::paramIds::drive, 80.0f);
    setParameter (original, kicker::paramIds::driveMode, 2.0f);
    setParameter (original, kicker::paramIds::tone, 6000.0f);
    setParameter (original, kicker::paramIds::level, -6.0f);
    setParameter (original, kicker::paramIds::velSens, 0.0f);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    KickerAudioProcessor restored;
    restored.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));

    for (auto* parameter : original.getParameters())
    {
        const auto id = dynamic_cast<juce::RangedAudioParameter*> (parameter)->getParameterID();
        CAPTURE (id);
        CHECK_THAT (restored.state.getRawParameterValue (id)->load(), WithinAbs (original.state.getRawParameterValue (id)->load(), 0.0));
        CHECK_FALSE (juce::approximatelyEqual (restored.state.getRawParameterValue (id)->load(), KickerAudioProcessor().state.getRawParameterValue (id)->load()));
    }
}

TEST_CASE ("Loading garbage state leaves defaults in place")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;

    const char junk[] = "not a kicker state";
    processor.setStateInformation (junk, sizeof (junk));

    CHECK_THAT (getParameter (processor, kicker::paramIds::tune), WithinAbs (kicker::KickParams {}.tuneHz, 0.0));
}

TEST_CASE ("Host parameters reach the sound")
{
    juce::ScopedJuceInitialiser_GUI juce;
    constexpr double sampleRate = 48000.0;

    SECTION ("higher Tune gives a higher tail frequency")
    {
        KickerAudioProcessor low;
        KickerAudioProcessor high;
        setParameter (high, kicker::paramIds::tune, 80.0f);

        CHECK_THAT (tailFrequency (renderNote (low, sampleRate, 0.3), sampleRate), WithinAbs (55.0, 2.0));
        CHECK_THAT (tailFrequency (renderNote (high, sampleRate, 0.3), sampleRate), WithinAbs (80.0, 2.0));
    }

    SECTION ("Level -12 dB lowers the peak by about 12 dB")
    {
        KickerAudioProcessor normal;
        KickerAudioProcessor quiet;
        setParameter (quiet, kicker::paramIds::level, -12.0f);

        const auto peak = [] (const std::vector<float>& x)
        {
            float p = 0.0f;
            for (const float v : x)
                p = std::max (p, std::abs (v));
            return p;
        };

        const double ratioDb = 20.0 * std::log10 (peak (renderNote (quiet, sampleRate, 0.3)) / peak (renderNote (normal, sampleRate, 0.3)));
        CHECK_THAT (ratioDb, WithinAbs (-12.0, 0.2));
    }
}
