#pragma once

#include "dsp/Params.h"

namespace rumbler
{
// 4-pole (24 dB/oct) ladder lowpass, solved with zero-delay feedback, with a tanh stage at its input
// where the feedback joins, as in the analog ladders. Resonance 0..1 maps to a feedback gain that stops
// short of 4, so the filter squelches near the top but never self-oscillates.
class LadderFilter
{
public:
    static constexpr float maxFeedback = 3.6f;

    void prepare (double sampleRate);
    void reset();
    // Cutoff in Hz (clamped to 10 Hz .. 0.45 x sample rate) and resonance 0..1. Cheap enough to call every sample.
    void setParams (float cutoffHz, float resonance);
    float process (float input);

private:
    double sampleRate = 44100.0;
    float gain = 0.0f;     // G = g / (1 + g)
    float feedback = 0.0f;
    float state[4] {};
};

// Two-pole state-variable filter (topology-preserving transform), giving lowpass, bandpass and highpass at once.
class StateVariableFilter
{
public:
    struct Outputs
    {
        float lowPass;
        float bandPass;
        float highPass;
    };

    void prepare (double sampleRate);
    void reset();
    void setParams (float cutoffHz, float q);
    Outputs process (float input);

private:
    double sampleRate = 44100.0;
    float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float ic1 = 0.0f, ic2 = 0.0f;
};

// The Body filter: LP 12 and BP and HP from one state-variable filter; LP 24 is two in series,
// the resonance on the first.
class MultimodeFilter
{
public:
    static constexpr float maxQ = 10.0f;

    void prepare (double sampleRate);
    void reset();
    void setParams (FilterMode mode, float cutoffHz, float resonance);
    float process (float input);

private:
    FilterMode mode = FilterMode::lp24;
    StateVariableFilter first;
    StateVariableFilter second;
};

// Resonance 0..1 to the Q the Body filter uses: 0.707 (no peak) up to MultimodeFilter::maxQ.
float resonanceToQ (float resonance);
}
