#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
#include <memory>

#include "RenderExport.h"

using kicker::render::applyArgument;

TEST_CASE ("KickerRender sets Hold and every other documented name")
{
    kicker::render::Settings s;
    CHECK (applyArgument ("hold=100", s));
    CHECK_THAT (s.params.holdMs, Catch::Matchers::WithinAbs (100.0, 0.0));

    CHECK (applyArgument ("sr=48000", s));
    CHECK (s.sampleRate == 48000);
    for (const char* argument : { "tune=50", "shape=0.5", "decay=300", "tail=0.1", "taildecay=1500", "sweep=24", "sweeptime=30", "click=0.2",
                                  "clicktone=4000", "clicklength=5", "drive=0.4", "drivemode=2", "tone=8000", "level=-3" })
    {
        CAPTURE (argument);
        CHECK (applyArgument (argument, s));
    }
    CHECK (s.params.driveMode == kicker::DriveMode::fold);
    CHECK_THAT (s.params.tailLevel, Catch::Matchers::WithinAbs (0.1, 1.0e-7));
    CHECK_THAT (s.params.tailDecayMs, Catch::Matchers::WithinAbs (1500.0, 0.0));
    CHECK_THAT (s.params.levelDb, Catch::Matchers::WithinAbs (-3.0, 0.0));
}

TEST_CASE ("KickerRender rejects unknown names and bad values without changing anything")
{
    kicker::render::Settings s;
    for (const char* argument : { "hodl=100", "hold", "hold=", "=100", "hold=abc", "hold=10ms", "" })
    {
        CAPTURE (argument);
        CHECK_FALSE (applyArgument (argument, s));
    }
    CHECK_THAT (s.params.holdMs, Catch::Matchers::WithinAbs (kicker::KickParams {}.holdMs, 0.0));
    CHECK (s.sampleRate == 44100);
}

TEST_CASE ("The usage text lists Hold")
{
    CHECK (std::string (kicker::render::usage).find (" hold ") != std::string::npos);
    CHECK (std::string (kicker::render::usage).find (" taildecay ") != std::string::npos);
}

TEST_CASE ("KickerRender keeps 1 second with the tail off and renders a tail until it is silent")
{
    kicker::render::Settings s;
    REQUIRE (applyArgument ("sr=48000", s));
    CHECK (kicker::render::renderForExport (s).size() == 48000);

    // Tail at full level over 3 s: -100 dB (the voice's cut-off) after 5 s. The old fixed 1 s render
    // stopped with the tail still at about -10 dB.
    REQUIRE (applyArgument ("tail=1", s));
    REQUIRE (applyArgument ("taildecay=3000", s));
    const auto samples = kicker::render::renderForExport (s);
    CHECK (samples.size() > static_cast<size_t> (5.0 * 48000));
    CHECK (samples.size() < static_cast<size_t> (5.1 * 48000));

    float lastPeak = 0.0f;
    for (auto i = samples.size() - 480; i < samples.size(); ++i) // last 10 ms
        lastPeak = std::max (lastPeak, std::abs (samples[i]));
    CHECK (lastPeak < 1.0e-5f);
}

TEST_CASE ("KickerRender writes a WAV whose duration matches the render")
{
    kicker::render::Settings s;
    REQUIRE (applyArgument ("sr=48000", s));
    REQUIRE (applyArgument ("tail=1", s));
    REQUIRE (applyArgument ("taildecay=3000", s));
    const auto samples = kicker::render::renderForExport (s);

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("KickerRenderTest", ".wav");
    REQUIRE (kicker::render::writeWav (file.getFullPathName().toStdString(), samples, s.sampleRate));

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
    REQUIRE (reader != nullptr);
    CHECK (reader->sampleRate == 48000.0);
    CHECK (reader->numChannels == 1);
    CHECK (reader->bitsPerSample == 32);
    CHECK (reader->usesFloatingPointData);
    CHECK (reader->lengthInSamples == static_cast<juce::int64> (samples.size()));
    CHECK (static_cast<double> (reader->lengthInSamples) / reader->sampleRate > 5.0);
    reader.reset();
    file.deleteFile();
}
