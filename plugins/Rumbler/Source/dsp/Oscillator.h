#pragma once

#include "dsp/Params.h"

namespace rumbler
{
// Free-running oscillator. Saw, square and pulse are band-limited with PolyBLEP; the triangle and sine are
// plain (their harmonics fall off fast enough for a bass synth).
class Oscillator
{
public:
    void prepare (double sampleRate);
    void reset (double startPhase = 0.0);
    void setFrequency (double hz);

    // pulseWidth is used by Waveform::pulse only; square is a 50 % pulse.
    float next (Waveform waveform, float pulseWidth = 0.5f);
    float nextSine();
    float nextTriangle();

    double getPhase() const { return phase; }

private:
    void advance();

    double sampleRate = 44100.0;
    double phase = 0.0;
    double increment = 0.0;
};

// PolyBLEP residual for a step at phase 0, for a phase t in [0, 1) advancing by dt per sample.
float polyBlep (double t, double dt);

// MIDI note (fractional) to Hz, A4 = 440 Hz.
double noteToHz (double note);
}
