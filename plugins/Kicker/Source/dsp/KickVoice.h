#pragma once

#include <cstdint>
#include <vector>

#include "Parameters.h"

namespace kicker
{
// Monophonic kick. Any note-on retriggers the same sound; the note number is ignored.
// On retrigger the ringing hit is moved to a tail slot and faded out over ~2 ms.
//
// Parameter changes:
// - Latched at note-on: Tune, Shape, Hold, Decay, Tail, Tail Decay, Sweep, Sweep Time, Click Level/Tone/Length, Vel Sens.
//   These shape a single hit, so a change applies from the next note.
// - Smoothed per sample (~10 ms): Drive, Tone, Level. These act on the output and can move mid-note
//   without zipper noise.
// - Drive Mode switches at the next block.
class KickVoice
{
public:
    void prepare (double sampleRate);
    void setParams (const KickParams& newParams);
    void trigger (int midiVelocity);
    void render (float* output, int numSamples);
    float renderSample();
    bool isActive() const { return current.active || tail.active; }
    double getSampleRate() const { return sampleRate; }

private:
    struct Hit
    {
        bool active = false;
        KickParams latched;
        double phase = 0.0;
        int64_t samples = 0;
        float velocityGain = 1.0f;
        float tailDb = 0.0f;     // Tail level in dB, set when the tail is on
        uint32_t noiseState = 0;
        float clickLow = 0.0f;   // SVF state for click high-pass
        float clickBand = 0.0f;
        float toneState = 0.0f;  // one-pole low-pass state
    };

    struct Smoothed
    {
        float drive = 0.0f;
        float toneHz = 0.0f;
        float levelGain = 0.0f;
    };

    float renderHit (Hit& hit);
    float shape (float x) const;

    KickParams params;
    Smoothed smoothed;
    float levelGainTarget = 1.0f;
    bool smoothedPrimed = false;
    float smoothingCoeff = 1.0f;
    double sampleRate = 44100.0;
    Hit current;
    Hit tail;
    int tailFadeRemaining = 0;
    int tailFadeLength = 1;
};

// Time from note-on until the amp envelope is 60 dB down, including Hold and the tail.
float envelopeLengthMs (const KickParams& params);

// Level of the amp envelope (without its 0.5 ms attack) at tMs after note-on, in dB below full level,
// as the voice applies it; for drawing the envelope.
float ampEnvelopeDb (const KickParams& params, float tMs);

// Point (ms after note-on) where the tail takes over from the body decay, or a negative value with the tail off.
float tailTakeoverMs (const KickParams& params);

// Time from note-on until the voice goes silent (both envelopes below its -100 dB cut-off).
float hitLengthMs (const KickParams& params);

// Renders one full-velocity kick offline, e.g. for drawing it. Allocates; not for the audio thread.
std::vector<float> renderKick (const KickParams& params, double sampleRate, int numSamples);
}
