#pragma once

#include <cstdint>

#include "Parameters.h"

namespace kicker
{
// Monophonic kick. Any note-on retriggers the same sound; the note number is ignored.
// On retrigger the ringing hit is moved to a tail slot and faded out over ~2 ms.
class KickVoice
{
public:
    void prepare (double sampleRate);
    void setParams (const KickParams& newParams) { params = newParams; }
    void trigger (int midiVelocity);
    void render (float* output, int numSamples);
    float renderSample();
    bool isActive() const { return current.active || tail.active; }
    double getSampleRate() const { return sampleRate; }

private:
    struct Hit
    {
        bool active = false;
        double phase = 0.0;
        int64_t samples = 0;
        float velocityGain = 1.0f;
        uint32_t noiseState = 0;
        float clickLow = 0.0f;   // SVF state for click high-pass
        float clickBand = 0.0f;
        float toneState = 0.0f;  // one-pole low-pass state
    };

    float renderHit (Hit& hit);
    float shape (float x) const;

    KickParams params;
    double sampleRate = 44100.0;
    Hit current;
    Hit tail;
    int tailFadeRemaining = 0;
    int tailFadeLength = 1;
};
}
