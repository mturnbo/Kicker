#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

#include "TestHelpers.h"

namespace
{
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using testing::renderNote;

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

    REQUIRE (processor.getParameters().size() == 16);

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
    CHECK_THAT (getParameter (processor, kicker::paramIds::hold), WithinAbs (defaults.holdMs, 0.0));
    CHECK_THAT (getParameter (processor, kicker::paramIds::tailLevel), WithinAbs (defaults.tailLevel * 100.0f, 0.0));
    CHECK_THAT (getParameter (processor, kicker::paramIds::tailDecay), WithinRel (defaults.tailDecayMs, 1.0e-4f));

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
    setParameter (original, kicker::paramIds::hold, 75.0f);
    setParameter (original, kicker::paramIds::tailLevel, 12.0f);
    setParameter (original, kicker::paramIds::tailDecay, 1800.0f);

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

TEST_CASE ("Parameter IDs are stable, with Hold, Tail and Tail Decay added last")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;

    const juce::StringArray expected { "tune", "shape", "decay", "sweep", "sweepTime", "clickLevel", "clickTone",
                                       "clickLength", "drive", "driveMode", "tone", "level", "velSens", "hold",
                                       "tailLevel", "tailDecay" };
    juce::StringArray ids;
    for (auto* parameter : processor.getParameters())
        ids.add (dynamic_cast<juce::RangedAudioParameter*> (parameter)->getParameterID());
    CHECK (ids == expected);

    // Hold is new in this version, so AU hosts get a higher version hint for it than for the originals.
    auto* hold = dynamic_cast<juce::RangedAudioParameter*> (processor.state.getParameter (kicker::paramIds::hold));
    auto* tune = dynamic_cast<juce::RangedAudioParameter*> (processor.state.getParameter (kicker::paramIds::tune));
    CHECK (hold->getVersionHint() > tune->getVersionHint());
    for (const auto* id : { kicker::paramIds::tailLevel, kicker::paramIds::tailDecay })
        CHECK (dynamic_cast<juce::RangedAudioParameter*> (processor.state.getParameter (id))->getVersionHint() == hold->getVersionHint());
}

TEST_CASE ("Tail covers 0-100 % with an easy low end, and reads 0 % only when off")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    auto* tail = processor.state.getParameter (kicker::paramIds::tailLevel);

    CHECK_THAT (tail->convertFrom0to1 (0.0f), WithinAbs (0.0, 0.0));
    CHECK_THAT (tail->convertFrom0to1 (1.0f), WithinAbs (100.0, 1.0e-3));
    CHECK_THAT (tail->convertFrom0to1 (tail->getDefaultValue()), WithinAbs (0.0, 0.0)); // off
    CHECK_THAT (tail->convertFrom0to1 (0.5f), WithinAbs (15.0, 1.0e-2));                // half the knob is 0-15 %
    CHECK (tail->getText (tail->convertTo0to1 (10.0f), 32) == "10 %");
    CHECK (tail->getText (tail->convertTo0to1 (25.0f), 32) == "25 %");
    // "0 %" means off: anything below 0.01 % (-80 dB) is off, in the readout and in the sound.
    CHECK (tail->getText (0.0f, 32) == "0 %");
    CHECK (tail->getText (tail->convertTo0to1 (0.005f), 32) == "0 %");
    CHECK (tail->getText (1.0e-7f, 32) == "0 %");
    CHECK (tail->getText (tail->convertTo0to1 (0.01f), 32) == "0.01 %");
    CHECK (tail->getText (tail->convertTo0to1 (0.05f), 32) == "0.05 %");
    CHECK (tail->getText (tail->convertTo0to1 (0.4f), 32) == "0.4 %");
    CHECK (tail->getText (tail->convertTo0to1 (2.5f), 32) == "2.5 %");
    for (const char* off : { "0", "0 %", "0.0 %", "0.005" })
    {
        CAPTURE (off);
        CHECK_FALSE (kicker::tailIsOn ({ .tailLevel = tail->convertFrom0to1 (tail->getValueForText (off)) / 100.0f }));
    }
    CHECK_THAT (tail->convertFrom0to1 (tail->getValueForText ("0.4")), WithinAbs (0.4, 1.0e-3));
}

TEST_CASE ("Every Tail readout is plain, says off only when off, and reads back the same")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    auto* tail = processor.state.getParameter (kicker::paramIds::tailLevel);
    const auto isOn = [] (float plainPercent) { return kicker::tailIsOn ({ .tailLevel = plainPercent / 100.0f }); };

    // The whole knob, with extra points packed into the bottom sliver where the skew is steepest.
    std::vector<float> positions;
    for (int i = 0; i <= 2000; ++i)
        positions.push_back (static_cast<float> (i) / 2000.0f);
    for (float n = 1.0e-9f; n < 0.01f; n *= 1.3f)
        positions.push_back (n);

    int onCount = 0, offCount = 0;
    for (const float normalised : positions)
    {
        const float plain = tail->convertFrom0to1 (normalised);
        const auto text = tail->getText (normalised, 32);
        const float readBack = tail->convertFrom0to1 (tail->getValueForText (text));
        CAPTURE (normalised, plain, text, readBack);

        CHECK_FALSE (text.containsIgnoreCase ("e-"));
        CHECK_FALSE (text.containsIgnoreCase ("e+"));
        CHECK ((text == "0 %") == ! isOn (plain));
        CHECK (isOn (readBack) == isOn (plain));
        if (isOn (plain))
        {
            ++onCount;
            const float lastDigit = plain < 0.1f ? 1.0e-4f : (plain < 9.95f ? 0.1f : 1.0f);
            CHECK_THAT (readBack, WithinAbs (plain, 0.5f * lastDigit + 1.0e-5f));
        }
        else
        {
            ++offCount;
        }
    }
    CHECK (onCount > 1000);
    CHECK (offCount > 10);
}

TEST_CASE ("A Tail setting that reads 0 % sounds exactly like Tail off")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor off;
    const auto reference = testing::renderNote (off, 48000.0, 2.0);

    KickerAudioProcessor sliver;
    auto* tail = sliver.state.getParameter (kicker::paramIds::tailLevel);
    tail->setValueNotifyingHost (tail->convertTo0to1 (0.0099f)); // just under the 0.01 % threshold
    REQUIRE (tail->getCurrentValueAsText() == "0 %");
    REQUIRE (sliver.currentParams().tailLevel > 0.0f);
    CHECK (testing::renderNote (sliver, 48000.0, 2.0) == reference);
}

TEST_CASE ("Tail Decay covers 50 ms to 3 s, centred on 600 ms")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    auto* tailDecay = processor.state.getParameter (kicker::paramIds::tailDecay);
    CHECK_THAT (tailDecay->convertFrom0to1 (0.0f), WithinAbs (50.0, 1.0e-3));
    CHECK_THAT (tailDecay->convertFrom0to1 (1.0f), WithinAbs (3000.0, 1.0e-2));
    CHECK_THAT (tailDecay->convertFrom0to1 (tailDecay->getDefaultValue()), WithinRel (600.0, 1.0e-4));
    CHECK_THAT (tailDecay->convertFrom0to1 (0.5f), WithinRel (600.0, 1.0e-4));
}

TEST_CASE ("Hold covers 0 to 200 ms, defaults to 0 and is easy to set short")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    auto* hold = processor.state.getParameter (kicker::paramIds::hold);

    CHECK_THAT (hold->convertFrom0to1 (0.0f), WithinAbs (0.0, 0.0));
    CHECK_THAT (hold->convertFrom0to1 (1.0f), WithinAbs (200.0, 1.0e-3));
    CHECK_THAT (hold->convertFrom0to1 (hold->getDefaultValue()), WithinAbs (0.0, 0.0));
    CHECK_THAT (hold->convertFrom0to1 (0.5f), WithinAbs (40.0, 1.0e-2)); // half the knob is 0-40 ms
    CHECK (hold->getText (hold->convertTo0to1 (25.0f), 32) == "25 ms");
    CHECK_THAT (hold->convertFrom0to1 (hold->getValueForText ("120")), WithinAbs (120.0, 1.0e-2));
}

TEST_CASE ("State saved before Hold and Tail existed loads with them off")
{
    juce::ScopedJuceInitialiser_GUI juce;

    KickerAudioProcessor older;
    setParameter (older, kicker::paramIds::decay, 650.0f);
    juce::MemoryBlock saved;
    older.getStateInformation (saved);

    // Remove the newer parameters from the saved XML, as a session saved by 0.10.0 or earlier would be.
    auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), static_cast<int> (saved.getSize()));
    REQUIRE (xml != nullptr);
    for (const auto* id : { kicker::paramIds::hold, kicker::paramIds::tailLevel, kicker::paramIds::tailDecay })
    {
        auto* element = xml->getChildByAttribute ("id", id);
        REQUIRE (element != nullptr);
        xml->removeChildElement (element, true);
        REQUIRE (xml->getChildByAttribute ("id", id) == nullptr);
    }
    juce::MemoryBlock oldState;
    juce::AudioProcessor::copyXmlToBinary (*xml, oldState);

    KickerAudioProcessor restored;
    setParameter (restored, kicker::paramIds::hold, 120.0f);
    setParameter (restored, kicker::paramIds::tailLevel, 40.0f);
    setParameter (restored, kicker::paramIds::tailDecay, 2500.0f);
    restored.setStateInformation (oldState.getData(), static_cast<int> (oldState.getSize()));

    CHECK_THAT (getParameter (restored, kicker::paramIds::hold), WithinAbs (0.0, 0.0));
    CHECK_THAT (getParameter (restored, kicker::paramIds::tailLevel), WithinAbs (0.0, 0.0));
    CHECK_THAT (getParameter (restored, kicker::paramIds::tailDecay), WithinRel (600.0, 1.0e-4));
    CHECK_THAT (getParameter (restored, kicker::paramIds::decay), WithinAbs (650.0, 1.0e-2));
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

TEST_CASE ("Reported tail length covers the longest possible hit")
{
    juce::ScopedJuceInitialiser_GUI juce;
    KickerAudioProcessor processor;
    for (const auto* id : { kicker::paramIds::hold, kicker::paramIds::decay, kicker::paramIds::tailLevel,
                            kicker::paramIds::tailDecay, kicker::paramIds::clickLength })
        processor.state.getParameter (id)->setValueNotifyingHost (1.0f);

    // Play one maximum-length hit through the processor and find when it last makes a sound.
    constexpr double sampleRate = 48000.0;
    const auto out = testing::renderNote (processor, sampleRate, 8.0);
    size_t lastAudible = 0;
    for (size_t i = 0; i < out.size(); ++i)
        if (out[i] != 0.0f)
            lastAudible = i;
    const double ringsFor = static_cast<double> (lastAudible + 1) / sampleRate;

    const double reported = processor.getTailLengthSeconds();
    CAPTURE (ringsFor, reported);
    CHECK (ringsFor > 5.0);
    CHECK (reported >= ringsFor);
    CHECK (reported < ringsFor + 0.2);

    // Constant, so hosts that ask once get the right answer whatever the settings are later.
    processor.state.getParameter (kicker::paramIds::tailLevel)->setValueNotifyingHost (0.0f);
    CHECK_THAT (processor.getTailLengthSeconds(), WithinAbs (reported, 0.0));
}
