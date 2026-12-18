#include "dsp/MonoNoteTracker.h"

#include <algorithm>

namespace rumbler
{
NoteDecision MonoNoteTracker::noteOn (int note, int velocity, int accentThreshold)
{
    if (note < 0 || note > 127)
        return {};

    // A repeated note-on for a held note moves it to the top rather than holding it twice.
    remove (note);
    const bool overlapping = numHeld > 0;

    const HeldNote entry { note, velocity, velocity >= accentThreshold };
    held[static_cast<size_t> (numHeld++)] = entry;

    return { overlapping ? NoteDecision::Action::slide : NoteDecision::Action::start, entry.note, entry.velocity, entry.accent };
}

NoteDecision MonoNoteTracker::noteOff (int note)
{
    const bool wasSounding = getCurrentNote() == note;
    if (! remove (note) || ! wasSounding)
        return {};

    if (numHeld == 0)
        return { NoteDecision::Action::release, note, 0, false };

    const auto& fallback = held[static_cast<size_t> (numHeld - 1)];
    return { NoteDecision::Action::slide, fallback.note, fallback.velocity, fallback.accent };
}

void MonoNoteTracker::reset()
{
    numHeld = 0;
}

bool MonoNoteTracker::remove (int note)
{
    const auto end = held.begin() + numHeld;
    const auto found = std::find_if (held.begin(), end, [note] (const HeldNote& h) { return h.note == note; });
    if (found == end)
        return false;

    std::copy (found + 1, end, found);
    --numHeld;
    return true;
}
}
