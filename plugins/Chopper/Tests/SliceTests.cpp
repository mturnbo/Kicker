#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "Onsets.h"
#include "PluginProcessor.h"
#include "TestHelpers.h"

// These tests check exact values on purpose: slices are computed from exact onset times and saved bit for bit.
#pragma clang diagnostic ignored "-Wfloat-equal"

using Catch::Matchers::WithinAbs;

namespace
{
const std::vector<double> beats { 0.0, 0.25, 0.5, 0.75, 1.0 };

void checkSlice (chopper::Slice slice, double start, double end)
{
    INFO ("slice " << slice.start << " to " << slice.end << ", expected " << start << " to " << end);
    CHECK_THAT (slice.start, WithinAbs (start, 1.0e-12));
    CHECK_THAT (slice.end, WithinAbs (end, 1.0e-12));
}

juce::MemoryBlock saveState (ChopperAudioProcessor& processor)
{
    juce::MemoryBlock block;
    processor.getStateInformation (block);
    return block;
}

void restoreState (ChopperAudioProcessor& processor, const juce::MemoryBlock& block)
{
    processor.setStateInformation (block.getData(), static_cast<int> (block.getSize()));
}

struct StateListener : juce::AudioProcessorListener
{
    int changes = 0;
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details) override
    {
        if (details.nonParameterStateChanged)
            ++changes;
    }
};
}

TEST_CASE ("A new slice starts where the pad below ends and runs to the next beat")
{
    chopper::Slices slices {};
    const double length = 1.2;

    SECTION ("chained across pads, the last cut at the end of the sample")
    {
        const double expected[][2] = { { 0.0, 0.25 }, { 0.25, 0.5 }, { 0.5, 0.75 }, { 0.75, 1.0 }, { 1.0, 1.2 } };
        for (int pad = 0; pad < 5; ++pad)
        {
            slices[static_cast<size_t> (pad)] = chopper::nextDefaultSlice (pad, slices, beats, length);
            checkSlice (slices[static_cast<size_t> (pad)], expected[pad][0], expected[pad][1]);
        }
        // No room left.
        CHECK (chopper::nextDefaultSlice (5, slices, beats, length).isEmpty());
    }
    SECTION ("with no beats, slices run 0.5 s")
    {
        const std::vector<double> none;
        slices[0] = chopper::nextDefaultSlice (0, slices, none, length);
        slices[1] = chopper::nextDefaultSlice (1, slices, none, length);
        slices[2] = chopper::nextDefaultSlice (2, slices, none, length);
        checkSlice (slices[0], 0.0, 0.5);
        checkSlice (slices[1], 0.5, 1.0);
        checkSlice (slices[2], 1.0, 1.2);
    }
    SECTION ("a beat right at the start doesn't make a tiny slice")
    {
        checkSlice (chopper::nextDefaultSlice (0, slices, { 0.002, 0.3 }, length), 0.0, 0.3);
    }
    SECTION ("empty pads below are skipped; with none set, a pad starts at 0")
    {
        slices[0] = { 0.0, 0.25 };
        checkSlice (chopper::nextDefaultSlice (2, slices, beats, length), 0.25, 0.5);
        slices[0] = {};
        checkSlice (chopper::nextDefaultSlice (6, slices, beats, length), 0.0, 0.25);
    }
    SECTION ("a pad below whose slice was moved later sets the start")
    {
        slices[0] = { 0.6, 0.8 };
        checkSlice (chopper::nextDefaultSlice (1, slices, beats, length), 0.8, 1.0);
    }
    SECTION ("a new sample gets a slice on pad 1 only")
    {
        const auto first = chopper::firstSlices (beats, length);
        checkSlice (first[0], 0.0, 0.25);
        for (size_t pad = 1; pad < first.size(); ++pad)
            CHECK (first[pad].isEmpty());
        for (const auto& slice : chopper::firstSlices (beats, 0.0))
            CHECK (slice.isEmpty());
    }
    SECTION ("a sample shorter than a slice gives pad 1 all of it")
    {
        checkSlice (chopper::nextDefaultSlice (0, slices, {}, 0.3), 0.0, 0.3);
    }
}

TEST_CASE ("Dragging a slice's edges keeps them in the sample and apart")
{
    const chopper::Slice slice { 0.5, 1.0 };
    const double length = 2.0;
    const std::vector<double> none;
    const double min = chopper::minSliceSeconds;

    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::start, -0.2, length, none, 0.0), 0.3, 1.0);
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::start, -3.0, length, none, 0.0), 0.0, 1.0);
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::start, 5.0, length, none, 0.0), 1.0 - min, 1.0);
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::end, 0.25, length, none, 0.0), 0.5, 1.25);
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::end, 9.0, length, none, 0.0), 0.5, 2.0);
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::end, -9.0, length, none, 0.0), 0.5, 0.5 + min);
}

TEST_CASE ("Dragging a slice's body moves it and keeps its length")
{
    const chopper::Slice slice { 0.5, 1.0 };
    const std::vector<double> none;
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::body, 0.25, 2.0, none, 0.0), 0.75, 1.25);
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::body, -2.0, 2.0, none, 0.0), 0.0, 0.5);
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::body, 4.0, 2.0, none, 0.0), 1.5, 2.0);
}

TEST_CASE ("Edges snap to the nearest beat within the radius, and only then")
{
    const chopper::Slice slice { 0.25, 0.5 };
    const double radius = 0.02;

    // The end dragged to 0.735 lands on the beat at 0.75; to 0.7 it's too far from any.
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::end, 0.235, 2.0, beats, radius), 0.25, 0.75);
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::end, 0.2, 2.0, beats, radius), 0.25, 0.7);
    // Without targets (snapping off, or Command held) nothing snaps.
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::end, 0.235, 2.0, {}, radius), 0.25, 0.735);
    // The start snaps too.
    checkSlice (chopper::dragSlice (slice, chopper::SliceHandle::start, -0.24, 2.0, beats, radius), 0.0, 0.5);

    // The body snaps whichever edge is nearer a beat.
    const chopper::Slice body { 0.1, 0.3 };
    checkSlice (chopper::dragSlice (body, chopper::SliceHandle::body, 0.14, 2.0, beats, radius), 0.25, 0.45); // start 0.24 → 0.25
    checkSlice (chopper::dragSlice (body, chopper::SliceHandle::body, 0.195, 2.0, beats, radius), 0.3, 0.5); // end 0.495 → 0.5

    CHECK (chopper::snapToNearest (0.26, beats, 0.02) == 0.25);
    CHECK (chopper::snapToNearest (0.3, beats, 0.02) == 0.3);
    CHECK (chopper::snapToNearest (0.375, beats, 0.2) == 0.25); // a tie goes to the earlier beat
}

TEST_CASE ("Clicking pads 1 to 8 in order chops a drum loop on its beats")
{
    testing::TemporaryFolder folder;
    std::vector<double> hits;
    for (int step = 0; step < 8; ++step)
        hits.push_back (step * 0.25);
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("loop.wav"), testing::clickLoop (hits, 2.0, 44100.0), 44100.0);

    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());
    REQUIRE (processor.getSample()->onsets.size() == hits.size());

    // Pad 1 has its slice from the load; the others get theirs on their first click.
    CHECK_FALSE (processor.getSlice (0).isEmpty());
    for (int pad = 1; pad < 8; ++pad)
    {
        CHECK (processor.getSlice (pad).isEmpty());
        CHECK (processor.assignDefaultSlice (pad));
    }
    for (int pad = 0; pad < 8; ++pad)
    {
        const auto slice = processor.getSlice (pad);
        INFO ("pad " << pad + 1);
        CHECK_THAT (slice.start, WithinAbs (hits[static_cast<size_t> (pad)], 0.005));
        CHECK_THAT (slice.end, WithinAbs (pad < 7 ? hits[static_cast<size_t> (pad) + 1] : 2.0, 0.005));
        if (pad > 0)
            CHECK (slice.start == processor.getSlice (pad - 1).end); // no gaps or overlaps
    }

    // A pad that already has a slice keeps it.
    const auto before = processor.getSlice (3);
    CHECK_FALSE (processor.assignDefaultSlice (3));
    CHECK (processor.getSlice (3).start == before.start);
    // The sample is used up: pad 9 has no room.
    CHECK_FALSE (processor.assignDefaultSlice (8));
    CHECK (processor.getSlice (8).isEmpty());
}

TEST_CASE ("Pads get no default slice without a sample, and a cleared pad starts again")
{
    ChopperAudioProcessor processor;
    CHECK_FALSE (processor.assignDefaultSlice (0));
    CHECK (processor.getSlice (0).isEmpty());

    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("tone.wav"), testing::makeSignal (1, 44100 * 2, 44100.0), 44100.0);
    REQUIRE (processor.loadFile (file).wasOk());
    REQUIRE (processor.assignDefaultSlice (1));
    checkSlice (processor.getSlice (1), 0.5, 1.0);

    processor.clearSlice (1);
    CHECK (processor.getSlice (1).isEmpty());
    processor.setSlice (0, { 0.0, 0.8 });
    REQUIRE (processor.assignDefaultSlice (1));
    checkSlice (processor.getSlice (1), 0.8, 1.3);
}

TEST_CASE ("Slice changes, clears and the snap toggle tell the host the state changed")
{
    juce::ScopedJuceInitialiser_GUI messageManager;
    StateListener listener;
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("tone.wav"), testing::makeSignal (1, 44100 * 2, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());
    processor.sendPendingHostNotification();
    processor.addListener (&listener);

    REQUIRE (processor.assignDefaultSlice (1));
    processor.sendPendingHostNotification();
    CHECK (listener.changes == 1);

    processor.clearSlice (1);
    processor.sendPendingHostNotification();
    CHECK (listener.changes == 2);

    processor.clearSlice (1); // already empty: nothing to say
    processor.sendPendingHostNotification();
    CHECK (listener.changes == 2);

    processor.setSnapToBeats (false);
    processor.sendPendingHostNotification();
    CHECK (listener.changes == 3);

    processor.notifyStateChanged(); // what the editor calls when a drag ends
    processor.sendPendingHostNotification();
    CHECK (listener.changes == 4);
    processor.removeListener (&listener);
}

TEST_CASE ("Snap to beats is saved; it's on in new instances and in states from before it existed")
{
    ChopperAudioProcessor processor;
    CHECK (processor.getSnapToBeats());
    processor.setSnapToBeats (false);

    ChopperAudioProcessor restored;
    restoreState (restored, saveState (processor));
    CHECK_FALSE (restored.getSnapToBeats());

    // A step 2 state has no snap setting, and keeps its even chops.
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("loop.wav"), testing::makeSignal (1, 44100 * 3, 44100.0), 44100.0);
    ChopperAudioProcessor stepTwo;
    REQUIRE (stepTwo.loadFile (file).wasOk());
    for (int pad = 0; pad < 6; ++pad)
        stepTwo.setSlice (pad, { pad * 0.5, pad * 0.5 + 0.5 });
    auto xml = juce::AudioProcessor::getXmlFromBinary (saveState (stepTwo).getData(), static_cast<int> (saveState (stepTwo).getSize()));
    REQUIRE (xml != nullptr);
    xml->removeAttribute ("snapToBeats");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);

    restored.setSnapToBeats (false);
    restoreState (restored, old);
    CHECK (restored.getSnapToBeats());
    for (int pad = 0; pad < 6; ++pad)
        checkSlice (restored.getSlice (pad), pad * 0.5, pad * 0.5 + 0.5);
    CHECK (restored.getSlice (6).isEmpty());
}

TEST_CASE ("Onsets are found again when a state is restored")
{
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("loop.wav"),
                                               testing::clickLoop ({ 0.0, 0.3, 0.6 }, 1.0, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());
    ChopperAudioProcessor restored;
    restoreState (restored, saveState (processor));
    REQUIRE (restored.getSample() != nullptr);
    const auto& onsets = restored.getSample()->onsets;
    REQUIRE (onsets.size() == 3);
    CHECK_THAT (onsets[1], WithinAbs (0.3, 0.005));
}

TEST_CASE ("Editing slices while the audio thread plays them is safe")
{
    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("loop.wav"), testing::makeSignal (2, 44100 * 4, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    processor.prepareToPlay (44100.0, 64);
    REQUIRE (processor.loadFile (file).wasOk());

    std::atomic<bool> done { false };
    std::thread editor ([&]
    {
        juce::Random random (3);
        while (! done.load())
        {
            const double start = random.nextDouble() * 3.0;
            processor.setSlice (random.nextInt (chopper::numPads), { start, start + random.nextDouble() });
        }
    });

    juce::AudioBuffer<float> block (2, 64);
    for (int b = 0; b < 2000; ++b)
    {
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 36 + b % chopper::numPads, 1.0f), b % 64);
        processor.processBlock (block, midi);
        for (int pad = 0; pad < chopper::numPads; ++pad)
        {
            const auto slice = processor.getSlice (pad);
            REQUIRE ((slice.isEmpty() || slice.end - slice.start <= 1.0)); // never a start from one write and an end from another
        }
    }
    done.store (true);
    editor.join();
}

TEST_CASE ("A sample shorter than the minimum slice is one slice, all of it")
{
    chopper::Slices slices {};
    slices[0] = chopper::nextDefaultSlice (0, slices, {}, 0.004);
    checkSlice (slices[0], 0.0, 0.004);
    CHECK (chopper::nextDefaultSlice (1, slices, {}, 0.004).isEmpty()); // nothing left
    checkSlice (chopper::firstSlices ({ 0.0 }, 0.004)[0], 0.0, 0.004);
    // Dragging can't make it longer than the sample or empty.
    checkSlice (chopper::dragSlice (slices[0], chopper::SliceHandle::end, -1.0, 0.004, {}, 0.0), 0.0, 0.004);

    testing::TemporaryFolder folder;
    const auto file = testing::writeAudioFile (folder.directory.getChildFile ("tick.wav"), testing::makeSignal (1, 176, 44100.0), 44100.0);
    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (file).wasOk());
    const auto slice = processor.getSlice (0);
    CHECK_FALSE (slice.isEmpty());
    CHECK_THAT (slice.end, WithinAbs (176.0 / 44100.0, 1.0e-12));
    CHECK_FALSE (processor.assignDefaultSlice (1));
}

TEST_CASE ("Moving a slice snaps the edge whose beat is really nearer, never a rounding error")
{
    // The start lands 2 ms from a beat; the end has none near. (0.010 + 0.5) - 0.5 isn't exactly 0.010.
    checkSlice (chopper::dragSlice ({ 0.0, 0.5 }, chopper::SliceHandle::body, 0.010, 2.0, { 0.012 }, 0.005), 0.012, 0.512);
    // An edge landing exactly on a beat counts as snapped, and beats the other edge's near one.
    checkSlice (chopper::dragSlice ({ 0.0, 0.5 }, chopper::SliceHandle::body, 0.25, 2.0, { 0.25, 0.751 }, 0.005), 0.25, 0.75);
    // The end's beat is nearer: the end snaps.
    checkSlice (chopper::dragSlice ({ 0.0, 0.5 }, chopper::SliceHandle::body, 0.25, 2.0, { 0.247, 0.751 }, 0.005), 0.251, 0.751);
    CHECK_FALSE (chopper::nearestTarget (0.3, { 0.25, 0.5 }, 0.01).has_value());
    CHECK (*chopper::nearestTarget (0.25, { 0.25, 0.5 }, 0.0) == 0.25);
}

TEST_CASE ("Stereo hits of opposite polarity are found as beats")
{
    std::vector<double> hits;
    for (int step = 0; step < 8; ++step)
        hits.push_back (step * 0.25);
    const auto left = testing::clickLoop (hits, 2.0, 44100.0);
    juce::AudioBuffer<float> stereo (2, left.getNumSamples());
    stereo.copyFrom (0, 0, left, 0, 0, left.getNumSamples());
    stereo.copyFrom (1, 0, left, 0, 0, left.getNumSamples());
    stereo.applyGain (1, 0, stereo.getNumSamples(), -1.0f); // the two sides cancel in a mix

    const auto onsets = chopper::detectOnsets (stereo, 44100.0);
    REQUIRE (onsets.size() == hits.size());
    for (size_t i = 0; i < hits.size(); ++i)
        CHECK_THAT (onsets[i], WithinAbs (hits[i], 0.005));

    // And so pad 1 gets a beat-long slice, not the 0.5 s fallback.
    CHECK_THAT (chopper::firstSlices (onsets, 2.0)[0].end, WithinAbs (0.25, 0.005));
}

TEST_CASE ("An edit begun on a sample that has since been replaced is dropped")
{
    testing::TemporaryFolder folder;
    ChopperAudioProcessor processor;
    REQUIRE (processor.loadFile (testing::writeAudioFile (folder.directory.getChildFile ("a.wav"), testing::makeSignal (1, 44100, 44100.0), 44100.0)).wasOk());
    const auto first = processor.getSample();
    CHECK (processor.setSliceForSample (0, { 0.1, 0.2 }, first.get()));
    checkSlice (processor.getSlice (0), 0.1, 0.2);

    REQUIRE (processor.loadFile (testing::writeAudioFile (folder.directory.getChildFile ("b.wav"), testing::makeSignal (1, 88200, 44100.0), 44100.0)).wasOk());
    const auto loaded = processor.getSlice (0);
    CHECK_FALSE (processor.setSliceForSample (0, { 0.3, 0.4 }, first.get()));
    checkSlice (processor.getSlice (0), loaded.start, loaded.end);
    CHECK_FALSE (processor.setSliceForSample (0, { 0.3, 0.4 }, nullptr));
}

TEST_CASE ("Saving while slices are being edited never saves an empty slice")
{
    ChopperAudioProcessor processor;
    for (int pad = 0; pad < chopper::numPads; ++pad)
        processor.setSlice (pad, { 0.1, 0.2 });

    std::atomic<bool> done { false };
    std::thread editor ([&]
    {
        juce::Random random (9);
        while (! done.load())
        {
            const double start = random.nextDouble();
            processor.setSlice (random.nextInt (chopper::numPads), { start, start + 0.1 });
        }
    });

    for (int save = 0; save < 300; ++save)
    {
        const auto block = saveState (processor);
        const auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), static_cast<int> (block.getSize()));
        REQUIRE (xml != nullptr);
        const auto* slices = xml->getChildByName ("Slices");
        REQUIRE (slices != nullptr);
        for (const auto* slice : slices->getChildIterator())
            REQUIRE (slice->getDoubleAttribute ("end") > slice->getDoubleAttribute ("start"));
    }
    done.store (true);
    editor.join();
}
