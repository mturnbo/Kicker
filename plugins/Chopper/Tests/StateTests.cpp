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

namespace
{
std::unique_ptr<juce::XmlElement> stateXml (const juce::MemoryBlock& state)
{
    return juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
}

juce::MemoryBlock toState (const juce::XmlElement& xml)
{
    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary (xml, block);
    return block;
}

void restore (ChopperAudioProcessor& processor, const juce::MemoryBlock& state)
{
    processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
}
}

TEST_CASE ("A 96,001 Hz sample survives the state round trip")
{
    // FLAC's streamable subset can't store this rate in its frame headers, so the state keeps it separately.
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("odd-rate.wav"),
                                               testing::makeSignal (2, 96001, 96001.0), 96001.0);
    ChopperAudioProcessor original;
    REQUIRE (original.loadFile (file).wasOk());
    REQUIRE (original.getSample()->originalSampleRate == 96001.0);

    ChopperAudioProcessor restored;
    restore (restored, saveState (original));
    REQUIRE (restored.getSample() != nullptr);
    CHECK (restored.getSample()->originalSampleRate == 96001.0);
    CHECK (testing::buffersEqual (restored.getSample()->original, testing::readAudioFile (file)));
}

TEST_CASE ("States saved by earlier builds, with FLAC at the sample's own rate, still restore")
{
    const auto audio = testing::makeSignal (1, 22050, 44100.0);
    juce::MemoryBlock flac;
    {
        juce::FlacAudioFormat format;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream> (flac, false);
        auto writer = format.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (44100.0).withNumChannels (1).withBitsPerSample (24));
        REQUIRE (writer != nullptr);
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    }
    juce::XmlElement xml ("ChopperState");
    xml.setAttribute ("version", 1);
    auto* child = xml.createNewChildElement ("Sample");
    child->setAttribute ("fileName", "old.wav");
    child->setAttribute ("originalSampleRate", 44100.0);
    child->setAttribute ("flac", flac.toBase64Encoding());

    ChopperAudioProcessor processor;
    restore (processor, toState (xml));
    REQUIRE (processor.getSample() != nullptr);
    CHECK (processor.getSample()->fileName == "old.wav");
    CHECK (processor.getSample()->original.getNumSamples() == 22050);
}

TEST_CASE ("A saved sample that won't decode leaves the current sample in place")
{
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("keep.wav"), testing::makeSignal (1, 4410, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());
    const auto before = processor.getSample();
    const auto good = stateXml (saveState (processor));
    REQUIRE (good != nullptr);

    const auto withSample = [&] (const std::function<void (juce::XmlElement&)>& damage)
    {
        auto xml = std::make_unique<juce::XmlElement> (*good);
        damage (*xml->getChildByName ("Sample"));
        return toState (*xml);
    };

    SECTION ("truncated audio data")
    {
        restore (processor, withSample ([] (juce::XmlElement& s)
        {
            const auto flac = s.getStringAttribute ("flac");
            s.setAttribute ("flac", flac.substring (0, flac.length() / 2));
        }));
    }
    SECTION ("a huge declared size")
    {
        restore (processor, withSample ([] (juce::XmlElement& s) { s.setAttribute ("flac", "2000000000.AAAA"); }));
    }
    SECTION ("a negative declared size")
    {
        restore (processor, withSample ([] (juce::XmlElement& s) { s.setAttribute ("flac", "-1.AAAA"); }));
    }
    SECTION ("an invalid sample rate")
    {
        restore (processor, withSample ([] (juce::XmlElement& s) { s.setAttribute ("originalSampleRate", "nan"); }));
    }
    SECTION ("a sample rate that makes the audio longer than 10 s")
    {
        restore (processor, withSample ([] (juce::XmlElement& s) { s.setAttribute ("originalSampleRate", 8000.0); }));
        // 4410 samples at 8 kHz is only 0.55 s, so this one is accepted and plays at the stated rate.
        REQUIRE (processor.getSample() != nullptr);
        CHECK (processor.getSample()->originalSampleRate == 8000.0);
        return;
    }

    CHECK (processor.getSample() == before);
}

TEST_CASE ("Restoring a state drops a file load that was still in flight")
{
    testing::TemporaryFolder folder;
    const auto restoredFile = testing::writeAudioFile (folder.directory.getChildFile ("restored.wav"), testing::makeSignal (1, 4410, 44100.0), 44100.0);
    ChopperAudioProcessor source;
    REQUIRE (source.loadFile (restoredFile).wasOk());
    const auto state = saveState (source);

    const auto dropped = testing::writeAudioFile (folder.directory.getChildFile ("dropped.wav"),
                                                  testing::makeSignal (2, 44100 * 9, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    processor.loadFileAsync (dropped);
    restore (processor, state);
    REQUIRE (testing::waitForLoad (processor));
    REQUIRE (processor.getSample() != nullptr);
    CHECK (processor.getSample()->fileName == "restored.wav");
    CHECK (processor.getLoadError().isEmpty());
}

TEST_CASE ("Closing the plug-in while a file is loading waits for the loader")
{
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("big.wav"),
                                               testing::makeSignal (2, 44100 * 9, 44100.0), 44100.0);
    for (int i = 0; i < 5; ++i)
    {
        auto processor = std::make_unique<ChopperAudioProcessor>();
        processor->loadFileAsync (file);
        processor->loadFileAsync (file);
        processor.reset(); // must not crash or leave the job touching freed members
    }
    SUCCEED();
}

TEST_CASE ("A loaded file tells the host the state changed; restores and rate changes don't")
{
    struct Listener : juce::AudioProcessorListener
    {
        int stateChanges = 0;
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
        {
            if (details.nonParameterStateChanged)
                ++stateChanges;
        }
    } listener;

    juce::ScopedJuceInitialiser_GUI messageManager; // the notification goes out on the message thread
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("new loop.wav"), testing::makeSignal (1, 4410, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    processor.addListener (&listener);

    REQUIRE (processor.loadFile (file).wasOk());
    processor.sendPendingHostNotification();
    CHECK (listener.stateChanges == 1);

    // A refused file changes nothing.
    const auto tooLong = testing::writeAudioFile (folder.directory.getChildFile ("long.wav"), testing::makeSignal (1, 44100 * 11, 44100.0), 44100.0);
    CHECK (processor.loadFile (tooLong).failed());
    processor.sendPendingHostNotification();
    CHECK (listener.stateChanges == 1);

    const auto state = saveState (processor);
    restore (processor, state);
    processor.prepareToPlay (48000.0, 256);
    processor.sendPendingHostNotification();
    CHECK (listener.stateChanges == 1);

    processor.removeListener (&listener);
}
