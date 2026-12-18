#include "dsp/Drive.h"

#include <algorithm>
#include <cmath>

namespace rumbler
{
namespace
{
constexpr double smoothingSeconds = 0.02;
constexpr float maxDriveGain = 15.85f; // +24 dB
}

float driveShape (float x, float amount)
{
    const float a = std::clamp (amount, 0.0f, 1.0f);
    const float gain = 1.0f + (maxDriveGain - 1.0f) * a;
    const float saturated = std::tanh (gain * x) / std::sqrt (gain);
    return (1.0f - a) * x + a * saturated;
}

void Drive::prepare (double sampleRate)
{
    tone.prepare (sampleRate);
    amount.reset (sampleRate, smoothingSeconds);
    toneHz.reset (sampleRate, smoothingSeconds);
    mix.reset (sampleRate, smoothingSeconds);
    snap();
}

void Drive::snap()
{
    amount.setCurrentAndTargetValue (params.amount);
    toneHz.setCurrentAndTargetValue (std::clamp (params.toneHz, 20.0f, 20000.0f));
    mix.setCurrentAndTargetValue (params.mix);
    primed = true;
}

void Drive::setParams (const DriveParams& newParams)
{
    params = newParams;
    if (! primed)
    {
        snap();
        return;
    }
    amount.setTargetValue (params.amount);
    toneHz.setTargetValue (std::clamp (params.toneHz, 20.0f, 20000.0f));
    mix.setTargetValue (params.mix);
}

float Drive::process (float input)
{
    tone.setParams (toneHz.getNextValue(), 0.7071f);
    const float driven = tone.process (driveShape (input, amount.getNextValue())).lowPass;
    const float wet = mix.getNextValue();
    // Exactly the input when Mix is at 0 (the filter still runs, so turning Mix up starts from a warm state).
    if (juce::exactlyEqual (wet, 0.0f))
        return input;
    return input + wet * (driven - input);
}
}
