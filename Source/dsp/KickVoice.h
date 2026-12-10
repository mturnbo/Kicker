#pragma once

namespace kicker
{
// One kick, retriggered by any MIDI note. Synthesis is added in step 2; for now it renders silence.
class KickVoice
{
public:
    void prepare (double sampleRate);
    void trigger (float velocity);
    float renderSample();
    bool isActive() const { return active; }
    double getSampleRate() const { return sampleRate; }

private:
    double sampleRate = 44100.0;
    bool active = false;
};
}
