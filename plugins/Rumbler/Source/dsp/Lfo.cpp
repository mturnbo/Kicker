#include "dsp/Lfo.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace rumbler
{
double syncedRateHz (int division, double bpm)
{
    const double beats = lfoDivisionBeats[std::clamp (division, 0, numLfoDivisions - 1)];
    return std::clamp (bpm, 20.0, 999.0) / 60.0 / beats;
}

void Lfo::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    smoothingCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.001 * sampleRate)));
    retrigger();
    smoothed = raw();
}

void Lfo::setWave (LfoWave newWave)
{
    wave = newWave;
}

void Lfo::setRateHz (double hz)
{
    increment = std::clamp (hz, 0.0, 0.25 * sampleRate) / sampleRate;
}

void Lfo::retrigger()
{
    phase = 0.0;
    held = nextRandom();
}

float Lfo::nextRandom()
{
    randomState ^= randomState << 13;
    randomState ^= randomState >> 17;
    randomState ^= randomState << 5;
    return static_cast<float> (randomState) / 2147483648.0f - 1.0f;
}

float Lfo::raw()
{
    const double t = phase;
    switch (wave)
    {
        case LfoWave::sine: return static_cast<float> (std::sin (2.0 * std::numbers::pi * t));
        case LfoWave::triangle: return static_cast<float> (t < 0.5 ? 4.0 * t - 1.0 : 3.0 - 4.0 * t);
        case LfoWave::saw: return static_cast<float> (2.0 * t - 1.0);
        case LfoWave::square: return t < 0.5 ? 1.0f : -1.0f;
        case LfoWave::sampleAndHold: return held;
    }
    return 0.0f;
}

float Lfo::next()
{
    smoothed += smoothingCoeff * (raw() - smoothed);

    phase += increment;
    if (phase >= 1.0)
    {
        phase -= std::floor (phase);
        held = nextRandom();
    }
    return smoothed;
}
}
