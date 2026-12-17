#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <limits>

#include "PluginProcessor.h"
#include "TestHelpers.h"
#include "ui/SampleDisplay.h"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;

TEST_CASE ("A mono WAV loads with its name, rate and exact audio")
{
    testing::TemporaryFolder folder;
    const auto audio = testing::makeSignal (1, 44100, 44100.0);
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("kick loop.wav"), audio, 44100.0);

    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());

    const auto sample = processor.getSample();
    REQUIRE (sample != nullptr);
    CHECK (sample->fileName == "kick loop.wav");
    CHECK (sample->originalSampleRate == 44100.0);
    CHECK_THAT (sample->lengthSeconds(), WithinAbs (1.0, 1.0e-9));
    CHECK (testing::buffersEqual (sample->original, testing::readAudioFile (file)));
    for (int i = 0; i < audio.getNumSamples(); i += 97)
        CHECK_THAT (sample->original.getSample (0, i), WithinAbs (audio.getSample (0, i), 1.0e-4));
    CHECK (processor.getLoadError().isEmpty());
}

TEST_CASE ("A stereo 24-bit AIFF loads with both channels")
{
    testing::TemporaryFolder folder;
    const auto audio = testing::makeSignal (2, 24000, 48000.0);
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("break.aiff"), audio, 48000.0, 24);

    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());

    const auto sample = processor.getSample();
    REQUIRE (sample != nullptr);
    CHECK (sample->original.getNumChannels() == 2);
    CHECK (sample->originalSampleRate == 48000.0);
    CHECK (testing::buffersEqual (sample->original, testing::readAudioFile (file)));
}

TEST_CASE ("A FLAC file loads with its exact audio")
{
    testing::TemporaryFolder folder;
    const auto audio = testing::makeSignal (2, 22050, 44100.0);
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("break.flac"), audio, 44100.0, 24);

    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());
    const auto sample = processor.getSample();
    REQUIRE (sample != nullptr);
    CHECK (sample->fileName == "break.flac");
    CHECK (sample->original.getNumChannels() == 2);
    CHECK (testing::buffersEqual (sample->original, testing::readAudioFile (file)));
}

TEST_CASE ("Apple Lossless loads from .m4a and .caf, sample for sample")
{
    testing::TemporaryFolder folder;
    const auto wav = testing::writeAudioFile (folder.directory.getChildFile ("source.wav"),
                                              testing::makeSignal (2, 30000, 48000.0), 48000.0);
    const auto expected = testing::readAudioFile (wav);

    for (const char* name : { "loop.m4a", "loop.caf" })
    {
        CAPTURE (name);
        const auto alac = testing::convertToAppleLossless (wav, folder.directory.getChildFile (name));
        if (! alac.existsAsFile())
        {
            WARN ("Skipped: afconvert couldn't make an Apple Lossless file on this machine");
            continue;
        }

        ChopperAudioProcessor processor;
        REQUIRE (processor.loadFile (alac).wasOk());
        const auto sample = processor.getSample();
        REQUIRE (sample != nullptr);
        CHECK (sample->originalSampleRate == 48000.0);
        CHECK (testing::buffersEqual (sample->original, expected)); // lossless
    }
}

TEST_CASE ("A FLAC or Apple Lossless file over 10 s is refused too")
{
    testing::TemporaryFolder folder;
    ChopperAudioProcessor processor;

    const auto flac = testing::writeAudioFile (folder.directory.getChildFile ("long.flac"),
                                               testing::makeSignal (1, 44100 * 11, 44100.0), 44100.0);
    CHECK_THAT (processor.loadFile (flac).getErrorMessage().toStdString(), ContainsSubstring ("up to 10 s"));

    const auto wav = testing::writeAudioFile (folder.directory.getChildFile ("long.wav"),
                                              testing::makeSignal (1, 44100 * 11, 44100.0), 44100.0);
    if (const auto alac = testing::convertToAppleLossless (wav, folder.directory.getChildFile ("long.m4a")); alac.existsAsFile())
        CHECK_THAT (processor.loadFile (alac).getErrorMessage().toStdString(), ContainsSubstring ("up to 10 s"));
    CHECK (processor.getSample() == nullptr);
}

TEST_CASE ("MP3, FLAC and Apple Lossless files can be decoded on this platform")
{
    juce::AudioFormatManager formats;
    chopper::registerSampleFormats (formats);
    for (const char* extension : { "mp3", "flac", "m4a", "caf" })
    {
        CAPTURE (extension);
        CHECK (formats.findFormatForFileExtension (extension) != nullptr);
        CHECK (chopper::isSupportedSampleFile (juce::File ("/tmp/loop").withFileExtension (extension)));
    }
    CHECK (chopper::isSupportedSampleFile (juce::File ("/tmp/loop.mp3")));
    CHECK (chopper::isSupportedSampleFile (juce::File ("/tmp/LOOP.AIF")));
    CHECK_FALSE (chopper::isSupportedSampleFile (juce::File ("/tmp/notes.txt")));
}

TEST_CASE ("A file over 10 s is refused and the loaded sample stays")
{
    testing::TemporaryFolder folder;
    const auto shortFile = testing::writeAudioFile (folder.directory.getChildFile ("short.wav"),
                                                    testing::makeSignal (1, 22050, 44100.0), 44100.0);
    const auto longFile = testing::writeAudioFile (folder.directory.getChildFile ("long.wav"),
                                                   testing::makeSignal (1, 44100 * 10 + 4410, 44100.0), 44100.0);

    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (shortFile).wasOk());
    const auto before = processor.getSample();

    const auto result = processor.loadFile (longFile);
    CHECK (result.failed());
    CHECK_THAT (result.getErrorMessage().toStdString(), ContainsSubstring ("10.1 s") && ContainsSubstring ("up to 10 s"));
    CHECK (processor.getLoadError() == result.getErrorMessage());
    CHECK (processor.getSample() == before);

    // The next good load clears the message.
    REQUIRE (processor.loadFile (shortFile).wasOk());
    CHECK (processor.getLoadError().isEmpty());
}

TEST_CASE ("A file of exactly 10 s is accepted")
{
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("ten.wav"),
                                               testing::makeSignal (2, 441000, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    CHECK (processor.loadFile (file).wasOk());
}

TEST_CASE ("Unreadable, missing and unsupported files are refused with a message")
{
    testing::TemporaryFolder folder;
    ChopperAudioProcessor processor;

    const auto garbage = folder.directory.getChildFile ("garbage.wav");
    garbage.replaceWithText ("this is not audio");
    CHECK (processor.loadFile (garbage).failed());
    CHECK (processor.getLoadError().isNotEmpty());

    CHECK (processor.loadFile (folder.directory.getChildFile ("missing.wav")).failed());

    const auto text = folder.directory.getChildFile ("notes.txt");
    text.replaceWithText ("hello");
    CHECK (processor.loadFile (text).failed());

    CHECK (processor.getSample() == nullptr);
}

TEST_CASE ("More than two channels are refused")
{
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("surround.wav"),
                                               testing::makeSignal (3, 4410, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    const auto result = processor.loadFile (file);
    CHECK (result.failed());
    CHECK_THAT (result.getErrorMessage().toStdString(), ContainsSubstring ("mono or stereo"));
}

TEST_CASE ("Resampling scales the length by the rate ratio")
{
    const auto audio = testing::makeSignal (2, 44100, 44100.0);

    CHECK (chopper::resample (audio, 44100.0, 48000.0).getNumSamples() == 48000);
    CHECK (chopper::resample (audio, 44100.0, 96000.0).getNumSamples() == 96000);
    CHECK (chopper::resample (audio, 44100.0, 22050.0).getNumSamples() == 22050);
    CHECK (chopper::resample (testing::makeSignal (1, 1001, 44100.0), 44100.0, 48000.0).getNumSamples() == 1090);

    const auto same = chopper::resample (audio, 44100.0, 44100.0);
    CHECK (testing::buffersEqual (same, audio));
}

TEST_CASE ("Resampling keeps the waveform in time")
{
    // A plain sine at 44.1 kHz resampled to 48 kHz should still line up with the same sine at 48 kHz.
    constexpr double frequency = 440.0;
    juce::AudioBuffer<float> sine (1, 44100);
    for (int i = 0; i < sine.getNumSamples(); ++i)
        sine.setSample (0, i, static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * frequency * i / 44100.0)));

    const auto out = chopper::resample (sine, 44100.0, 48000.0);
    double worst = 0.0;
    for (int i = 100; i < out.getNumSamples() - 100; ++i)
    {
        const double expected = std::sin (2.0 * juce::MathConstants<double>::pi * frequency * i / 48000.0);
        worst = std::max (worst, std::abs (out.getSample (0, i) - expected));
    }
    CHECK (worst < 0.002);
}

TEST_CASE ("The sample is resampled to the host rate, again from the original when the rate changes")
{
    testing::TemporaryFolder folder;
    const auto audio = testing::makeSignal (1, 44100, 44100.0);
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("loop.wav"), audio, 44100.0);

    ChopperAudioProcessor processor;
    processor.prepareToPlay (48000.0, 512);
    REQUIRE (processor.loadFile (file).wasOk());
    CHECK (processor.getSample()->playbackSampleRate == 48000.0);
    CHECK (processor.getSample()->playback.getNumSamples() == 48000);

    processor.prepareToPlay (96000.0, 512);
    const auto sample = processor.getSample();
    CHECK (sample->playbackSampleRate == 96000.0);
    CHECK (sample->playback.getNumSamples() == 96000);
    CHECK (testing::buffersEqual (sample->original, testing::readAudioFile (file)));

    processor.prepareToPlay (44100.0, 512);
    CHECK (testing::buffersEqual (processor.getSample()->playback, sample->original));
}

TEST_CASE ("Loading on the loader thread sets the sample")
{
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("async.wav"),
                                               testing::makeSignal (2, 8820, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    processor.loadFileAsync (file);
    REQUIRE (testing::waitForLoad (processor));
    REQUIRE (processor.getSample() != nullptr);
    CHECK (processor.getSample()->fileName == "async.wav");
}

TEST_CASE ("Timeline: 0.1 s ticks and 0.5 s labels by default, adapted for short samples, zoom and long samples")
{
    const auto check = [] (double seconds, float width, double tick, double label)
    {
        const auto spacing = chopper::ui::chooseTimelineSpacing (seconds, width);
        CAPTURE (seconds, width);
        CHECK_THAT (spacing.tick, WithinAbs (tick, 1.0e-9));
        CHECK_THAT (spacing.label, WithinAbs (label, 1.0e-9));
    };

    check (4.21, 846.0f, 0.1, 0.5);
    check (10.0, 846.0f, 0.1, 0.5);
    check (1.0, 846.0f, 0.1, 0.5);
    check (0.8, 846.0f, 0.05, 0.25);
    check (0.3, 846.0f, 0.02, 0.1);
    check (0.05, 846.0f, 0.005, 0.025);
    check (0.01, 846.0f, 0.001, 0.005);       // zoomed in: ms ticks
    check (64.0 / 44100.0, 846.0f, 0.0001, 0.0005); // fully zoomed in
    check (10.0, 300.0f, 0.5, 2.5); // a narrow display spreads the labels out
}

TEST_CASE ("The peak cache gives the same min and max as reading the audio, for any range")
{
    juce::Random random (5);
    juce::AudioBuffer<float> audio (2, 44100 + 37); // not a whole number of blocks
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < audio.getNumSamples(); ++i)
            audio.setSample (channel, i, random.nextFloat() * 2.0f - 1.0f);
    audio.setSample (1, 30000, 1.5f);  // a peak only in the second channel
    audio.setSample (0, 44120, -1.25f); // and one in the last, short block

    const chopper::PeakCache cache (audio);
    const auto& levels = cache.getLevels();
    REQUIRE (levels.size() == 5);
    CHECK (levels[0].blockSize == 16);
    CHECK (levels[4].blockSize == 4096);
    CHECK (levels[0].lows.size() == static_cast<size_t> ((audio.getNumSamples() + 15) / 16));
    CHECK (levels[4].highs.size() == 11);

    const auto read = [&audio] (int start, int end)
    {
        float low = std::numeric_limits<float>::max(), high = std::numeric_limits<float>::lowest();
        for (int channel = 0; channel < 2; ++channel)
            for (int i = start; i < end; ++i)
            {
                low = juce::jmin (low, audio.getSample (channel, i));
                high = juce::jmax (high, audio.getSample (channel, i));
            }
        return juce::Range<float> (low, high);
    };

    std::vector<std::pair<int, int>> ranges { { 0, audio.getNumSamples() }, { 29990, 30010 }, { 44000, audio.getNumSamples() },
                                              { 5, 6 }, { 15, 17 }, { 4095, 8193 }, { 1000, 40000 } };
    for (int i = 0; i < 200; ++i)
    {
        const int start = random.nextInt (audio.getNumSamples() - 1);
        ranges.emplace_back (start, start + 1 + random.nextInt (audio.getNumSamples() - start - 1));
    }
    for (const auto& [start, end] : ranges)
    {
        CAPTURE (start, end);
        const auto expected = read (start, end);
        const auto found = cache.getRange (audio, start, end);
        CHECK (juce::exactlyEqual (found.getStart(), expected.getStart()));
        CHECK (juce::exactlyEqual (found.getEnd(), expected.getEnd()));
    }
    CHECK (cache.getRange (audio, 10, 10).isEmpty());
}

TEST_CASE ("Unsupported sample rates are refused before anything is allocated")
{
    for (const double rate : { 0.0, -44100.0, 1.0, 1.0e9, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity() })
    {
        CAPTURE (rate);
        CHECK_FALSE (chopper::isSupportedSampleRate (rate));
        const auto result = chopper::makeSample ("x.wav", testing::makeSignal (1, 100, 44100.0), rate, 44100.0);
        CHECK (std::holds_alternative<juce::String> (result));
    }
    CHECK (chopper::isSupportedSampleRate (44100.0));
    CHECK (chopper::isSupportedSampleRate (192000.0));
}

TEST_CASE ("Decoding a saved FLAC block refuses audio Chopper would never have saved")
{
    juce::AudioBuffer<float> out;

    // Longer than allowed.
    const auto tooLong = chopper::encodeFlac (testing::makeSignal (1, 8000 * 11, 8000.0));
    CHECK_FALSE (chopper::decodeFlac (tooLong, out, 8000 * 10));

    // More than two channels.
    const auto surround = chopper::encodeFlac (testing::makeSignal (3, 1000, 44100.0));
    CHECK_FALSE (chopper::decodeFlac (surround, out, 441000));

    // Not FLAC at all.
    const juce::MemoryBlock junk ("not flac", 8);
    CHECK_FALSE (chopper::decodeFlac (junk, out, 441000));

    const auto good = chopper::encodeFlac (testing::makeSignal (2, 1000, 44100.0));
    CHECK (chopper::decodeFlac (good, out, 441000));
    CHECK (out.getNumSamples() == 1000);
}

TEST_CASE ("Base64 audio data is refused if its declared size is too big or doesn't match the text")
{
    juce::MemoryBlock block ("abcdefgh", 8);
    const auto encoded = block.toBase64Encoding();
    juce::MemoryBlock out;
    CHECK (chopper::fromBoundedBase64 (encoded, out, 1024));
    CHECK (out == block);

    CHECK_FALSE (chopper::fromBoundedBase64 (encoded, out, 4));                     // over the limit
    CHECK_FALSE (chopper::fromBoundedBase64 ("2000000000.AAAA", out, chopper::maxFlacBytes)); // huge size claimed
    CHECK_FALSE (chopper::fromBoundedBase64 ("1000.AAAA", out, chopper::maxFlacBytes));       // more than the text holds
    CHECK_FALSE (chopper::fromBoundedBase64 ("-5.AAAA", out, chopper::maxFlacBytes));
    CHECK_FALSE (chopper::fromBoundedBase64 ("no dot", out, chopper::maxFlacBytes));
    CHECK_FALSE (chopper::fromBoundedBase64 ("99999999999999999999.AAAA", out, chopper::maxFlacBytes));
}
