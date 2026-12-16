#include <catch2/catch_test_macros.hpp>

#include "PluginProcessor.h"
#include "TestHelpers.h"

namespace
{
juce::MemoryBlock saveState (ChopperAudioProcessor& processor)
{
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    return block;
}
}

TEST_CASE ("State round trip restores the identical audio, name and rate")
{
    testing::TemporaryFolder folder;
    const auto audio = testing::makeSignal (2, 3 * 44100, 44100.0);
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("amen_120.wav"), audio, 44100.0);

    ChopperAudioProcessor original;
    REQUIRE (original.loadFile (file).wasOk());
    const auto state = saveState (original);

    ChopperAudioProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    const auto sample = restored.getSample();
    REQUIRE (sample != nullptr);
    CHECK (sample->fileName == "amen_120.wav");
    CHECK (sample->originalSampleRate == 44100.0);
    CHECK (testing::buffersEqual (sample->original, testing::readAudioFile (file)));
    CHECK (testing::buffersEqual (sample->original, original.getSample()->original));
}

TEST_CASE ("24-bit audio survives the state round trip exactly")
{
    // Every 24-bit value, as read from a 24-bit file, is stored exactly by 24-bit FLAC.
    juce::AudioBuffer<float> audio (1, 4096);
    juce::Random random (7);
    for (int i = 0; i < audio.getNumSamples(); ++i)
        audio.setSample (0, i, static_cast<float> (random.nextInt ({ -8388608, 8388607 })) / 8388608.0f);

    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("hi-res.wav"), audio, 96000.0, 24);
    ChopperAudioProcessor original;
    REQUIRE (original.loadFile (file).wasOk());
    const auto state = saveState (original);

    ChopperAudioProcessor restored;
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    REQUIRE (restored.getSample() != nullptr);
    CHECK (restored.getSample()->originalSampleRate == 96000.0);
    CHECK (testing::buffersEqual (restored.getSample()->original, testing::readAudioFile (file)));
}

TEST_CASE ("A Set reopens with its sample after the file has been moved or deleted")
{
    juce::MemoryBlock state;
    juce::AudioBuffer<float> audio;
    {
        testing::TemporaryFolder folder;
        const auto file = testing::writeAudioFile (folder.directory.getChildFile ("gone.wav"),
                                                   testing::makeSignal (1, 22050, 44100.0), 44100.0);
        audio = testing::readAudioFile (file);
        ChopperAudioProcessor original;
        REQUIRE (original.loadFile (file).wasOk());
        state = saveState (original);
    } // the folder and file are deleted here

    ChopperAudioProcessor restored;
    restored.prepareToPlay (48000.0, 256);
    restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    const auto sample = restored.getSample();
    REQUIRE (sample != nullptr);
    CHECK (sample->fileName == "gone.wav");
    CHECK (testing::buffersEqual (sample->original, audio));
    CHECK (sample->playbackSampleRate == 48000.0);
    CHECK (sample->playback.getNumSamples() == 24000);
}

TEST_CASE ("A state with no sample restores to no sample")
{
    ChopperAudioProcessor empty;
    const auto state = saveState (empty);

    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("x.wav"), testing::makeSignal (1, 1000, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());
    processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (processor.getSample() == nullptr);
}

TEST_CASE ("Corrupt state is ignored")
{
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("keep.wav"), testing::makeSignal (1, 1000, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());
    const auto before = processor.getSample();

    const char junk[] = "not a plug-in state";
    processor.setStateInformation (junk, sizeof (junk));
    CHECK (processor.getSample() == before);
}
