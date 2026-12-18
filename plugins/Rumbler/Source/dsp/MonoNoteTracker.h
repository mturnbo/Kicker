#pragma once

#include <array>

namespace rumbler
{
// What the mono voice should do after a MIDI note event.
struct NoteDecision
{
    enum class Action
    {
        none,    // nothing changes (e.g. releasing a note that isn't sounding)
        start,   // a new note: retrigger the envelopes
        slide,   // move to a new pitch without retriggering (overlapping notes, or falling back to a held note)
        release  // the last held note was released: release the envelopes
    };

    Action action = Action::none;
    int note = -1;
    int velocity = 0;
    bool accent = false;
};

// Held-note stack for a mono synth: the last note played wins, and releasing it falls back to the most
// recent note still held. A note that starts while another is held is a slide. Fixed size, no allocation.
class MonoNoteTracker
{
public:
    NoteDecision noteOn (int note, int velocity, int accentThreshold);
    NoteDecision noteOff (int note);
    void reset();

    int getNumHeld() const { return numHeld; }
    int getCurrentNote() const { return numHeld > 0 ? held[static_cast<size_t> (numHeld - 1)].note : -1; }

private:
    struct HeldNote
    {
        int note;
        int velocity;
        bool accent;
    };

    bool remove (int note);

    std::array<HeldNote, 128> held {};
    int numHeld = 0;
};
}
