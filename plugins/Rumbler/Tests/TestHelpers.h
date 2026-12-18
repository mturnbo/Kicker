#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "dsp/RumblerEngine.h"

namespace testing
{
constexpr double sampleRate = 48000.0;

inline int samplesFor (double ms) { return static_cast<int> (ms * 0.001 * sampleRate); }

inline std::vector<float> render (rumbler::RumblerEngine& engine, double ms)
{
    std::vector<float> out (static_cast<size_t> (samplesFor (ms)));
    engine.render (out.data(), static_cast<int> (out.size()));
    return out;
}

inline float peak (const std::vector<float>& signal)
{
    float result = 0.0f;
    for (const auto x : signal)
        result = std::max (result, std::abs (x));
    return result;
}

inline float rms (const std::vector<float>& signal)
{
    double sum = 0.0;
    for (const auto x : signal)
        sum += static_cast<double> (x) * x;
    return signal.empty() ? 0.0f : static_cast<float> (std::sqrt (sum / static_cast<double> (signal.size())));
}

// RMS of the sample-to-sample differences over the RMS: higher for a brighter sound.
inline float brightness (const std::vector<float>& signal)
{
    std::vector<float> differences;
    for (size_t i = 1; i < signal.size(); ++i)
        differences.push_back (signal[i] - signal[i - 1]);
    return rms (differences) / std::max (rms (signal), 1.0e-9f);
}

// Every sample is a normal number or exactly zero: no NaN, infinity or denormal.
inline bool allClean (const std::vector<float>& signal)
{
    return std::all_of (signal.begin(), signal.end(), [] (float x)
    {
        const int kind = std::fpclassify (x);
        return kind == FP_NORMAL || kind == FP_ZERO;
    });
}

inline bool allZero (const std::vector<float>& signal)
{
    return std::all_of (signal.begin(), signal.end(), [] (float x) { return juce::exactlyEqual (x, 0.0f); });
}

// Upward zero crossings per second.
inline double frequencyOf (const std::vector<float>& signal)
{
    int crossings = 0;
    for (size_t i = 1; i < signal.size(); ++i)
        if (signal[i - 1] < 0.0f && signal[i] >= 0.0f)
            ++crossings;
    return crossings * sampleRate / static_cast<double> (signal.size());
}

// Only the named layer sounds, at 0 dB, with velocity ignored.
enum class Solo
{
    squelch,
    body,
    sub
};

inline rumbler::RumblerParams solo (Solo layer, rumbler::RumblerParams p = {})
{
    p.squelch.levelDb = p.body.levelDb = p.sub.levelDb = 0.0f;
    p.squelch.mute = layer != Solo::squelch;
    p.body.mute = layer != Solo::body;
    p.sub.mute = layer != Solo::sub;
    p.voice.velocityAmount = 0.0f;
    return p;
}

inline void prepare (rumbler::RumblerEngine& engine, const rumbler::RumblerParams& params)
{
    engine.setParams (params);
    engine.prepare (sampleRate);
}
}
