#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "PluginProcessor.h"
#include "SampleHandoff.h"
#include "TestHelpers.h"

using Catch::Matchers::WithinAbs;

namespace
{
constexpr double rate = 44100.0;
constexpr int blockSize = 256;

struct PlaybackFixture
{
    testing::TemporaryFolder folder;
    ChopperAudioProcessor processor;

    PlaybackFixture() { processor.prepareToPlay (rate, blockSize); }

    void load (const char* name, int channels, int numSamples)
    {
        const auto file = testing::writeAudioFile (folder.directory.getChildFile (name),
                                                   testing::makeSignal (channels, numSamples, rate), rate);
        REQUIRE (processor.loadFile (file).wasOk());
    }

    // Renders blocks, with a note-on (velocity 0..1) at noteAt if it's not negative. Returns both channels.
    juce::AudioBuffer<float> render (int numBlocks, int noteAt = -1, float velocity = 1.0f)
    {
        juce::AudioBuffer<float> out (2, numBlocks * blockSize);
        juce::AudioBuffer<float> block (2, blockSize);
        for (int b = 0; b < numBlocks; ++b)
        {
            juce::MidiBuffer midi;
            if (noteAt >= b * blockSize && noteAt < (b + 1) * blockSize)
                midi.addEvent (juce::MidiMessage::noteOn (1, 36, velocity), noteAt - b * blockSize);
            processor.processBlock (block, midi);
            for (int channel = 0; channel < 2; ++channel)
                out.copyFrom (channel, b * blockSize, block, channel, 0, blockSize);
        }
        return out;
    }
};

float peak (const juce::AudioBuffer<float>& buffer, int start, int length)
{
    return juce::jmax (buffer.getMagnitude (0, start, length), buffer.getMagnitude (1, start, length));
}
}

TEST_CASE ("A MIDI note plays the whole sample from the exact sample it arrives on")
{
    PlaybackFixture f;
    f.load ("stereo.wav", 2, 1000);
    const auto sample = f.processor.getSample();

    constexpr int noteAt = 300; // in the second block
    const auto out = f.render (8, noteAt);

    CHECK (peak (out, 0, noteAt) == 0.0f);
    for (int channel = 0; channel < 2; ++channel)
        for (int i = 0; i < sample->playback.getNumSamples(); ++i)
            REQUIRE (juce::exactlyEqual (out.getSample (channel, noteAt + i), sample->playback.getSample (channel, i)));
    CHECK (peak (out, noteAt + 1000, out.getNumSamples() - noteAt - 1000) == 0.0f); // one-shot: silence after the end

    CHECK (f.processor.getMidiNoteCount() == 1);
    CHECK (f.processor.getHitCount() == 1);
}

TEST_CASE ("A mono sample plays on both channels")
{
    PlaybackFixture f;
    f.load ("mono.wav", 1, 500);
    const auto sample = f.processor.getSample();
    const auto out = f.render (4, 0);
    for (int i = 0; i < 500; ++i)
    {
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample->playback.getSample (0, i)));
        REQUIRE (juce::exactlyEqual (out.getSample (1, i), sample->playback.getSample (0, i)));
    }
}

TEST_CASE ("Velocity sets the level")
{
    PlaybackFixture f;
    f.load ("loop.wav", 1, 2000);
    const auto sample = f.processor.getSample();
    const auto out = f.render (10, 0, 0.5f);
    const float gain = juce::MidiMessage::noteOn (1, 36, 0.5f).getFloatVelocity(); // 64 / 127
    for (int i = 0; i < 2000; i += 37)
        CHECK_THAT (out.getSample (0, i), WithinAbs (gain * sample->playback.getSample (0, i), 1.0e-6));
}

TEST_CASE ("Play starts the sample, the playhead follows it, and Pause fades it out and holds the position")
{
    PlaybackFixture f;
    f.load ("long.wav", 2, 44100);
    CHECK_FALSE (f.processor.isPlaying());
    CHECK (f.processor.getPlayheadSeconds() < 0.0);

    f.processor.requestPlay();
    auto out = f.render (4);
    CHECK (f.processor.isPlaying());
    CHECK (f.processor.getHitCount() == 1);
    CHECK (f.processor.getMidiNoteCount() == 0);
    CHECK_THAT (f.processor.getPlayheadSeconds(), WithinAbs (4.0 * blockSize / rate, 1.0e-9));
    CHECK (peak (out, 0, out.getNumSamples()) > 0.1f);

    f.processor.requestPause();
    out = f.render (4);
    CHECK_FALSE (f.processor.isPlaying());
    const int fade = static_cast<int> (chopper::SamplePlayer::fadeSeconds * rate);
    CHECK (peak (out, 0, fade) > 0.0f);               // fading, not cut
    CHECK (peak (out, fade, out.getNumSamples() - fade) == 0.0f);
    // Paused: the playhead stays where it stopped.
    CHECK_THAT (f.processor.getPlayheadSeconds(), WithinAbs (4.0 * blockSize / rate, 1.0e-9));
}

TEST_CASE ("Play after Pause continues exactly where it stopped")
{
    PlaybackFixture f;
    f.load ("long.wav", 1, 44100);
    const auto sample = f.processor.getSample();

    f.processor.requestPlay();
    f.render (10);
    f.processor.requestPause();
    f.render (3);
    const int pausedAt = 10 * blockSize;

    f.processor.requestPlay();
    const auto out = f.render (20);
    CHECK (f.processor.isPlaying());
    CHECK_THAT (f.processor.getPlayheadSeconds(), WithinAbs ((pausedAt + 20 * blockSize) / rate, 1.0e-9));

    // After a short fade-in, the output is the sample from the paused position on.
    const int fade = static_cast<int> (chopper::SamplePlayer::fadeSeconds * rate);
    CHECK (std::abs (out.getSample (0, 0)) < std::abs (sample->playback.getSample (0, pausedAt)) + 1.0e-6f);
    for (int i = fade; i < 20 * blockSize; i += 17)
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample->playback.getSample (0, pausedAt + i)));
}

TEST_CASE ("Rewind while playing plays on from the start")
{
    PlaybackFixture f;
    f.load ("long.wav", 1, 44100);
    const auto sample = f.processor.getSample();
    f.processor.requestPlay();
    f.render (20);

    f.processor.requestRewind();
    const auto out = f.render (8);
    CHECK (f.processor.isPlaying());
    CHECK_THAT (f.processor.getPlayheadSeconds(), WithinAbs (8.0 * blockSize / rate, 1.0e-9));
    const int fade = static_cast<int> (chopper::SamplePlayer::fadeSeconds * rate);
    for (int i = fade; i < 8 * blockSize; i += 11)
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample->playback.getSample (0, i)));
}

TEST_CASE ("Rewind while paused moves the playhead to the start and stays paused")
{
    PlaybackFixture f;
    f.load ("long.wav", 1, 44100);
    const auto sample = f.processor.getSample();
    f.processor.requestPlay();
    f.render (20);
    f.processor.requestPause();
    f.render (1);

    f.processor.requestRewind();
    auto out = f.render (2);
    CHECK_FALSE (f.processor.isPlaying());
    CHECK (juce::exactlyEqual (f.processor.getPlayheadSeconds(), 0.0));
    CHECK (peak (out, 0, out.getNumSamples()) == 0.0f);

    // Play now starts at the beginning, with no fade-in.
    f.processor.requestPlay();
    out = f.render (4);
    for (int i = 0; i < 4 * blockSize; i += 7)
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample->playback.getSample (0, i)));
}

TEST_CASE ("Rewind and Pause while stopped do nothing")
{
    PlaybackFixture f;
    f.load ("long.wav", 1, 44100);
    f.processor.requestRewind();
    f.processor.requestPause();
    const auto out = f.render (2);
    CHECK_FALSE (f.processor.isPlaying());
    CHECK (f.processor.getPlayheadSeconds() < 0.0);
    CHECK (peak (out, 0, out.getNumSamples()) == 0.0f);
}

TEST_CASE ("A MIDI note while paused plays the whole sample from the start")
{
    PlaybackFixture f;
    f.load ("long.wav", 1, 44100);
    const auto sample = f.processor.getSample();
    f.processor.requestPlay();
    f.render (20);
    f.processor.requestPause();
    f.render (1);

    const auto out = f.render (4, 0);
    for (int i = 0; i < 4 * blockSize; i += 7)
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample->playback.getSample (0, i)));
}

TEST_CASE ("At the end of the sample playback stops and goes back to the start")
{
    PlaybackFixture f;
    f.load ("short.wav", 1, 600);
    const auto sample = f.processor.getSample();
    f.processor.requestPlay();
    f.render (1);
    CHECK (f.processor.isPlaying());
    f.render (3);
    CHECK_FALSE (f.processor.isPlaying());
    CHECK (f.processor.getPlayheadSeconds() < 0.0);

    f.processor.requestPlay();
    const auto out = f.render (1);
    for (int i = 0; i < blockSize; ++i)
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), sample->playback.getSample (0, i)));
}

TEST_CASE ("Retriggering restarts the sample and fades the previous hit out")
{
    PlaybackFixture f;
    f.load ("loop.wav", 1, 20000);
    const auto sample = f.processor.getSample();
    f.render (4, 0);
    const auto out = f.render (100, 10);

    // After the short fade, only the new hit is playing.
    const int fade = static_cast<int> (chopper::SamplePlayer::fadeSeconds * rate);
    for (int i = fade; i < 5000; i += 41)
        REQUIRE (juce::exactlyEqual (out.getSample (0, 10 + i), sample->playback.getSample (0, i)));
}

TEST_CASE ("With no sample, notes and Play are silent and safe")
{
    PlaybackFixture f;
    f.processor.requestPlay();
    const auto out = f.render (4, 100);
    CHECK (peak (out, 0, out.getNumSamples()) == 0.0f);
    CHECK_FALSE (f.processor.isPlaying());
    CHECK (f.processor.getMidiNoteCount() == 1);
}

TEST_CASE ("Loading a new sample during playback stops the old one, resets the position and plays the new one next")
{
    PlaybackFixture f;
    f.load ("first.wav", 2, 40000);
    f.render (4, 0);
    REQUIRE (f.processor.isPlaying());

    f.load ("second.wav", 1, 3000);
    auto out = f.render (2);
    CHECK_FALSE (f.processor.isPlaying());
    CHECK (f.processor.getPlayheadSeconds() < 0.0);
    CHECK (peak (out, 0, out.getNumSamples()) == 0.0f);

    const auto second = f.processor.getSample();
    out = f.render (20, 0);
    for (int i = 0; i < 3000; i += 13)
        REQUIRE (juce::exactlyEqual (out.getSample (0, i), second->playback.getSample (0, i)));
}

TEST_CASE ("Loading on the loader thread while audio plays is safe")
{
    PlaybackFixture f;
    f.load ("first.wav", 2, 40000);
    f.processor.requestPlay();

    for (int round = 0; round < 20; ++round)
    {
        f.processor.loadFileAsync (testing::writeAudioFile (f.folder.directory.getChildFile ("load" + juce::String (round) + ".wav"),
                                                            testing::makeSignal (round % 2 + 1, 4000 + round * 100, rate), rate));
        while (f.processor.isLoading())
        {
            f.render (1, 0);
            f.processor.freeReplacedSamples();
        }
    }
    REQUIRE (testing::waitForLoad (f.processor));
    CHECK (f.processor.getSample()->fileName == "load19.wav");
}

TEST_CASE ("The handoff frees a replaced sample only once the audio thread has moved on")
{
    chopper::SampleHandoff handoff;
    auto a = std::make_shared<const chopper::Sample>();
    auto b = std::make_shared<const chopper::Sample>();
    auto c = std::make_shared<const chopper::Sample>();
    std::weak_ptr<const chopper::Sample> weakA = a, weakB = b;

    CHECK (handoff.acquire() == nullptr);
    handoff.publish (std::move (a));
    CHECK (handoff.acquire() == weakA.lock().get());

    // The audio thread is still using A: publishing B keeps it.
    handoff.publish (std::move (b));
    CHECK_FALSE (weakA.expired());

    // Once the audio thread takes B, A can go.
    CHECK (handoff.acquire() == weakB.lock().get());
    handoff.collectGarbage();
    CHECK (weakA.expired());

    handoff.publish (std::move (c));
    CHECK_FALSE (weakB.expired()); // still in use until the next acquire
    handoff.acquire();
    handoff.collectGarbage();
    CHECK (weakB.expired());
    CHECK (handoff.numOwned() == 1);
}
