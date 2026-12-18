#include "dsp/Filters.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace rumbler
{
namespace
{
float prewarp (float cutoffHz, double sampleRate)
{
    const double hz = std::clamp (static_cast<double> (cutoffHz), 10.0, 0.45 * sampleRate);
    return static_cast<float> (std::tan (std::numbers::pi * hz / sampleRate));
}
}

void LadderFilter::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
    setParams (1000.0f, 0.0f);
}

void LadderFilter::reset()
{
    std::fill (std::begin (state), std::end (state), 0.0f);
}

void LadderFilter::setParams (float cutoffHz, float resonance)
{
    const float g = prewarp (cutoffHz, sampleRate);
    gain = g / (1.0f + g);
    feedback = std::clamp (resonance, 0.0f, 1.0f) * maxFeedback;
}

float LadderFilter::process (float input)
{
    const float G = gain;
    const float B = 1.0f - G;

    // Linear estimate of the last stage's output, solving the feedback loop without a unit delay.
    const float G2 = G * G;
    const float G4 = G2 * G2;
    const float S = G2 * G * B * state[0] + G2 * B * state[1] + G * B * state[2] + B * state[3];

    // Make up part of the bass the feedback takes away, as the resonance rises.
    const float x = input * (1.0f + 0.5f * feedback);
    const float estimate = (G4 * x + S) / (1.0f + feedback * G4);
    float u = std::tanh (x - feedback * estimate);

    for (auto& s : state)
    {
        const float v = (u - s) * G;
        const float y = v + s;
        s = y + v;
        u = y;
    }
    return u;
}

void StateVariableFilter::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
    setParams (1000.0f, 0.707f);
}

void StateVariableFilter::reset()
{
    ic1 = 0.0f;
    ic2 = 0.0f;
}

void StateVariableFilter::setParams (float cutoffHz, float q)
{
    g = prewarp (cutoffHz, sampleRate);
    k = 1.0f / std::max (q, 0.1f);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

StateVariableFilter::Outputs StateVariableFilter::process (float input)
{
    const float v3 = input - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    // Let a silent filter settle to exact zero rather than decay into denormals.
    if (std::abs (ic1) < 1.0e-15f)
        ic1 = 0.0f;
    if (std::abs (ic2) < 1.0e-15f)
        ic2 = 0.0f;
    return { v2, v1, input - k * v1 - v2 };
}

float resonanceToQ (float resonance)
{
    const float r = std::clamp (resonance, 0.0f, 1.0f);
    return 0.7071f * std::pow (MultimodeFilter::maxQ / 0.7071f, r);
}

void MultimodeFilter::prepare (double sampleRate)
{
    first.prepare (sampleRate);
    second.prepare (sampleRate);
}

void MultimodeFilter::reset()
{
    first.reset();
    second.reset();
}

void MultimodeFilter::setParams (FilterMode newMode, float cutoffHz, float resonance)
{
    if (newMode != mode)
    {
        mode = newMode;
        second.reset();
    }
    first.setParams (cutoffHz, resonanceToQ (resonance));
    if (mode == FilterMode::lp24)
        second.setParams (cutoffHz, 0.7071f);
}

float MultimodeFilter::process (float input)
{
    const auto out = first.process (input);
    switch (mode)
    {
        case FilterMode::lp12: return out.lowPass;
        case FilterMode::lp24: return second.process (out.lowPass).lowPass;
        case FilterMode::bandPass: return out.bandPass;
        case FilterMode::highPass: return out.highPass;
    }
    return out.lowPass;
}
}
