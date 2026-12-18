#pragma once

#include <cstdint>

#include "dsp/Params.h"

namespace rumbler
{
// One LFO, bipolar (-1..1). Sine, triangle, saw (rising), square and sample-and-hold (a new random level
// each cycle). The output goes through a ~1 ms smoother so the square, saw and S&H steps don't click.
class Lfo
{
public:
    static constexpr float minRateHz = 0.05f;
    static constexpr float maxRateHz = 20.0f;

    void prepare (double sampleRate);
    void setWave (LfoWave);
    void setRateHz (double hz);
    void retrigger();
    float next();

    double getPhase() const { return phase; }
    double getRateHz() const { return increment * sampleRate; }

private:
    float raw();
    float nextRandom();

    double sampleRate = 44100.0;
    double phase = 0.0;
    double increment = 0.0;
    LfoWave wave = LfoWave::triangle;
    uint32_t randomState = 0x2545f491u;
    float held = 0.0f;
    float smoothed = 0.0f;
    float smoothingCoeff = 1.0f;
};

// LFO rate in Hz for a synced division (index into lfoDivisionBeats) at a tempo in BPM.
double syncedRateHz (int division, double bpm);
}
