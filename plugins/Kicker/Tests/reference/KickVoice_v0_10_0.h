// Kicker 0.10.0 sound engine, copied verbatim from the v0.10.0 tag (Source/Parameters.h, Source/dsp/KickVoice.h
// and .cpp), with the namespace renamed and the headers merged. Tests render with it and with the current engine on the same machine
// and compiler, to prove that new features at their off settings leave the sound bit-identical to 0.10.0.
// Do not edit or reformat: regenerate it from the tag instead.
#pragma once

namespace kicker_v0_10_0
{
enum class DriveMode
{
    soft,
    hard,
    fold
};

// Sound parameters for one kick. Defaults were tuned by rendering and measuring against the
// reference kicks (see docs/reference-kicks.md, "Rendered default vs. reference").
// Host-exposed parameters (step 3) fill one of these per block.
struct KickParams
{
    float tuneHz = 55.0f;          // settled pitch of the body
    float shape = 0.0f;            // 0 = sine, 1 = triangle
    float decayMs = 280.0f;        // amp envelope reaches -60 dB at this time
    float sweepSemitones = 36.0f;  // starting pitch offset above Tune
    float sweepTimeMs = 25.0f;     // time constant of the pitch envelope (settles within 10% in ~3x this)
    float clickLevel = 0.5f;       // 0..1
    float clickToneHz = 5000.0f;   // high-pass cutoff of the noise click
    float clickLengthMs = 8.0f;    // click decays ~35 dB over this time
    float drive = 0.3f;            // 0..1
    DriveMode driveMode = DriveMode::soft;
    float toneHz = 20000.0f;       // output low-pass cutoff
    float levelDb = 0.0f;
    float velocitySensitivity = 0.7f; // 0 = velocity ignored, 1 = full range
};
}

#include <cstdint>
#include <vector>


namespace kicker_v0_10_0
{
// Monophonic kick. Any note-on retriggers the same sound; the note number is ignored.
// On retrigger the ringing hit is moved to a tail slot and faded out over ~2 ms.
//
// Parameter changes:
// - Latched at note-on: Tune, Shape, Decay, Sweep, Sweep Time, Click Level/Tone/Length, Vel Sens.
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

// Renders one full-velocity kick offline, e.g. for drawing it. Allocates; not for the audio thread.
std::vector<float> renderKick (const KickParams& params, double sampleRate, int numSamples);
}
