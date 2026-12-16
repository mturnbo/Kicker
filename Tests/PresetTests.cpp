#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

#include "TestHelpers.h"

namespace
{
using Catch::Matchers::WithinAbs;

struct Loudness
{
    float peak = 0.0f;
    double rmsDb = 0.0;
};

// Same measure as docs/reference-kicks.md: RMS from the start until the 5 ms envelope is 40 dB down.
Loudness measure (const std::vector<float>& x, double sampleRate)
{
    const auto window = static_cast<size_t> (0.005 * sampleRate);
    std::vector<double> envelope;
    for (size_t start = 0; start + window <= x.size(); start += window)
    {
        double sum = 0.0;
        for (size_t i = start; i < start + window; ++i)
            sum += static_cast<double> (x[i]) * x[i];
        envelope.push_back (std::sqrt (sum / static_cast<double> (window)));
    }

    const double loudest = *std::max_element (envelope.begin(), envelope.end());
    size_t lastLoud = 0;
    for (size_t i = 0; i < envelope.size(); ++i)
        if (envelope[i] > loudest * 0.01)
            lastLoud = i;

    const size_t end = (lastLoud + 1) * window;
    double sum = 0.0;
    Loudness result;
    for (size_t i = 0; i < end; ++i)
    {
        sum += static_cast<double> (x[i]) * x[i];
        result.peak = std::max (result.peak, std::abs (x[i]));
    }
    result.rmsDb = 10.0 * std::log10 (sum / static_cast<double> (end));
    return result;
}
}

TEST_CASE ("Factory presets are visible to the host")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;

    REQUIRE (processor.getNumPrograms() == 7);
    CHECK (processor.getProgramName (0) == "Init");
    CHECK (processor.getProgramName (1) == "808 Long");
    CHECK (processor.getProgramName (6) == "Sub Boom");
    CHECK (processor.getCurrentProgram() == 0);

    processor.setCurrentProgram (3);
    CHECK (processor.getCurrentProgram() == 3);
    CHECK (processor.presets.currentName() == "Techno Rumble");
}

TEST_CASE ("Each preset sets exactly its values and defaults elsewhere")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    const auto& presets = kicker::factoryPresets();

    // Load in reverse so every preset starts from a different, non-default state.
    for (int index = processor.presets.numFactoryPresets() - 1; index >= 0; --index)
    {
        const auto& preset = presets[static_cast<size_t> (index)];
        CAPTURE (preset.name);
        processor.presets.load (index);

        for (auto* parameter : processor.getParameters())
        {
            auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
            const auto id = ranged->getParameterID();
            CAPTURE (id);

            float expected = ranged->convertFrom0to1 (ranged->getDefaultValue());
            for (const auto& value : preset.values)
                if (id == value.parameterId)
                    expected = value.value;

            CHECK_THAT (processor.state.getRawParameterValue (id)->load(), WithinAbs (expected, 1.0e-3));
        }
    }
}

TEST_CASE ("Factory presets keep Hold at 0 and the tail off, so they sound as before")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;

    for (int index = 0; index < processor.presets.numFactoryPresets(); ++index)
    {
        processor.presets.load (index);
        CAPTURE (processor.presets.currentName());
        CHECK (processor.state.getRawParameterValue (kicker::paramIds::hold)->load() == 0.0f);
        CHECK (processor.state.getRawParameterValue (kicker::paramIds::tailLevel)->load() == 0.0f);
    }
}

TEST_CASE ("Every preset value names a real parameter and is in range")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;

    for (const auto& preset : kicker::factoryPresets())
    {
        for (const auto& value : preset.values)
        {
            CAPTURE (preset.name, value.parameterId);
            auto* parameter = processor.state.getParameter (value.parameterId);
            REQUIRE (parameter != nullptr);
            const auto& range = parameter->getNormalisableRange();
            CHECK (value.value >= range.start);
            CHECK (value.value <= range.end);
        }
    }
}

TEST_CASE ("Next and previous wrap around")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    testing::TemporaryPresetFolder folder;
    auto& presets = processor.presets;
    presets.setUserDirectory (folder.directory);

    presets.previous();
    CHECK (presets.currentIndex() == presets.numPresets() - 1);
    presets.next();
    CHECK (presets.currentIndex() == 0);
    presets.next();
    CHECK (presets.currentIndex() == 1);

    presets.load (99); // out of range is ignored
    CHECK (presets.currentIndex() == 1);
}

TEST_CASE ("Saved state reopens on the same preset")
{
    juce::ScopedJuceInitialiser_GUI juce;

    KickerAudioProcessor original;
    original.setCurrentProgram (4);

    juce::MemoryBlock saved;
    original.getStateInformation (saved);

    KickerAudioProcessor restored;
    restored.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));

    CHECK (restored.getCurrentProgram() == 4);
    CHECK (restored.presets.currentName() == "Hard Clip");
    CHECK_THAT (restored.state.getRawParameterValue (kicker::paramIds::drive)->load(), WithinAbs (80.0, 1.0e-3));
}

TEST_CASE ("Every preset peaks below 0 dBFS and is loudness-matched to Init")
{
    juce::ScopedJuceInitialiser_GUI juce;
    constexpr double sampleRate = 48000.0;

    KickerAudioProcessor init;
    const auto reference = measure (testing::renderNote (init, sampleRate, 1.5), sampleRate);

    for (int index = 0; index < init.presets.numFactoryPresets(); ++index)
    {
        KickerAudioProcessor processor;
        processor.setCurrentProgram (index);
        const auto loudness = measure (testing::renderNote (processor, sampleRate, 1.5), sampleRate);

        CAPTURE (processor.getProgramName (index), loudness.peak, loudness.rmsDb, reference.rmsDb);
        CHECK (loudness.peak < 1.0f);
        CHECK_THAT (loudness.rmsDb, WithinAbs (reference.rmsDb, 3.0));
    }
}
