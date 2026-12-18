#pragma once

namespace rumbler
{
// Pitch in semitones (MIDI note numbers) that moves to each new note either at once or in a straight
// line over the glide time, so a glide takes the same time however far it goes.
class Glide
{
public:
    void prepare (double sampleRate);
    void jumpTo (double note);
    void glideTo (double note, float glideMs);
    double next();

    double getCurrent() const { return current; }
    double getTarget() const { return target; }
    bool isGliding() const { return remaining > 0; }

private:
    double sampleRate = 44100.0;
    double current = 48.0;
    double target = 48.0;
    double step = 0.0;
    int remaining = 0;
};
}
