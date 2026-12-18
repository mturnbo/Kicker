#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "TestHelpers.h"
#include "dsp/Glide.h"
#include "dsp/MonoNoteTracker.h"

using Catch::Matchers::WithinAbs;
using namespace rumbler;
using Action = NoteDecision::Action;

TEST_CASE ("The first note starts; a note played while it is held slides")
{
    MonoNoteTracker tracker;
    const auto first = tracker.noteOn (48, 90, 100);
    CHECK (first.action == Action::start);
    CHECK (first.note == 48);

    const auto second = tracker.noteOn (55, 90, 100);
    CHECK (second.action == Action::slide);
    CHECK (second.note == 55);
    CHECK (tracker.getCurrentNote() == 55);
}

TEST_CASE ("Notes that don't overlap each start fresh")
{
    MonoNoteTracker tracker;
    tracker.noteOn (48, 90, 100);
    CHECK (tracker.noteOff (48).action == Action::release);
    CHECK (tracker.noteOn (50, 90, 100).action == Action::start);
}

TEST_CASE ("Last note priority: releasing the sounding note falls back to the latest note still held")
{
    MonoNoteTracker tracker;
    tracker.noteOn (40, 80, 100);
    tracker.noteOn (43, 110, 100);
    tracker.noteOn (47, 80, 100);

    // Releasing a note that isn't sounding changes nothing.
    CHECK (tracker.noteOff (43).action == Action::none);
    CHECK (tracker.getCurrentNote() == 47);

    const auto fallback = tracker.noteOff (47);
    CHECK (fallback.action == Action::slide);
    CHECK (fallback.note == 40);
    CHECK (fallback.velocity == 80);
    CHECK_FALSE (fallback.accent);

    CHECK (tracker.noteOff (40).action == Action::release);
    CHECK (tracker.getNumHeld() == 0);
}

TEST_CASE ("Falling back keeps the held note's own accent")
{
    MonoNoteTracker tracker;
    tracker.noteOn (40, 120, 100);
    tracker.noteOn (43, 60, 100);
    const auto fallback = tracker.noteOff (43);
    CHECK (fallback.note == 40);
    CHECK (fallback.accent);
}

TEST_CASE ("Accent is velocity at or above the threshold")
{
    MonoNoteTracker tracker;
    CHECK_FALSE (tracker.noteOn (40, 99, 100).accent);
    tracker.reset();
    CHECK (tracker.noteOn (40, 100, 100).accent);
    tracker.reset();
    CHECK (tracker.noteOn (40, 127, 100).accent);
    tracker.reset();
    CHECK (tracker.noteOn (40, 64, 64).accent);
    tracker.reset();
    CHECK_FALSE (tracker.noteOn (40, 127, 128).accent);
}

TEST_CASE ("A repeated note-on for a held note moves it to the top instead of holding it twice")
{
    MonoNoteTracker tracker;
    tracker.noteOn (40, 90, 100);
    tracker.noteOn (43, 90, 100);
    CHECK (tracker.noteOn (40, 90, 100).action == Action::slide);
    CHECK (tracker.getNumHeld() == 2);
    CHECK (tracker.noteOff (40).note == 43);
    CHECK (tracker.noteOff (43).action == Action::release);
}

TEST_CASE ("All 128 notes can be held, and out-of-range notes are ignored")
{
    MonoNoteTracker tracker;
    for (int note = 0; note < 128; ++note)
        tracker.noteOn (note, 90, 100);
    CHECK (tracker.getNumHeld() == 128);
    CHECK (tracker.noteOn (128, 90, 100).action == Action::none);
    CHECK (tracker.noteOn (-1, 90, 100).action == Action::none);
    CHECK (tracker.getCurrentNote() == 127);
    CHECK (tracker.noteOff (127).note == 126);
}

TEST_CASE ("Glide moves in a straight line and arrives exactly on time")
{
    Glide glide;
    glide.prepare (testing::sampleRate);
    glide.jumpTo (48.0);
    glide.glideTo (60.0, 100.0f);

    const int total = testing::samplesFor (100.0);
    for (int i = 0; i < total / 2; ++i)
        glide.next();
    CHECK_THAT (glide.getCurrent(), WithinAbs (54.0, 0.01));

    for (int i = total / 2; i < total; ++i)
        glide.next();
    CHECK (juce::exactlyEqual (glide.getCurrent(), 60.0));
    CHECK_FALSE (glide.isGliding());
    CHECK (juce::exactlyEqual (glide.next(), 60.0));
}

TEST_CASE ("Glide takes the same time for any interval, and zero time jumps")
{
    Glide glide;
    glide.prepare (testing::sampleRate);
    glide.jumpTo (36.0);
    glide.glideTo (37.0, 50.0f);
    int steps = 0;
    while (glide.isGliding())
    {
        glide.next();
        ++steps;
    }
    CHECK (steps == testing::samplesFor (50.0));

    glide.glideTo (72.0, 0.0f);
    CHECK (juce::exactlyEqual (glide.getCurrent(), 72.0));
    CHECK_FALSE (glide.isGliding());
}

TEST_CASE ("A new glide starts from wherever the previous one had got to")
{
    Glide glide;
    glide.prepare (testing::sampleRate);
    glide.jumpTo (48.0);
    glide.glideTo (60.0, 100.0f);
    for (int i = 0; i < testing::samplesFor (50.0); ++i)
        glide.next();
    glide.glideTo (48.0, 100.0f);
    const double next = glide.next();
    CHECK_THAT (next, WithinAbs (54.0, 0.01));
}
