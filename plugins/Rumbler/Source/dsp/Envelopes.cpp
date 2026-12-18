#include "dsp/Envelopes.h"

#include <algorithm>
#include <cmath>

namespace rumbler
{
namespace
{
constexpr float silence = envelopeSilence;
}

float releaseLengthMs (float releaseMs)
{
    return releaseMs * static_cast<float> (std::log (static_cast<double> (envelopeSilence)) / std::log (0.001));
}

float decayCoefficient (float timeMs, double sampleRate)
{
    const double samples = std::max (1.0, static_cast<double> (timeMs) * 0.001 * sampleRate);
    return static_cast<float> (std::exp (std::log (0.001) / samples));
}

void Adsr::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
    setParams (params);
}

void Adsr::reset()
{
    stage = Stage::idle;
    value = 0.0f;
}

void Adsr::setParams (const AdsrParams& newParams)
{
    params = newParams;
    params.sustain = std::clamp (params.sustain, 0.0f, 1.0f);
    const double attackSamples = std::max (1.0, static_cast<double> (params.attackMs) * 0.001 * sampleRate);
    attackStep = static_cast<float> (1.0 / attackSamples);
    decayCoeff = decayCoefficient (params.decayMs, sampleRate);
    releaseCoeff = decayCoefficient (params.releaseMs, sampleRate);
}

void Adsr::noteOn()
{
    stage = Stage::attack;
}

void Adsr::noteOff()
{
    if (stage != Stage::idle)
        stage = Stage::release;
}

float Adsr::next()
{
    switch (stage)
    {
        case Stage::idle:
            break;

        case Stage::attack:
            value += attackStep;
            if (value >= 1.0f)
            {
                value = 1.0f;
                stage = Stage::decay;
            }
            break;

        case Stage::decay:
            value = params.sustain + (value - params.sustain) * decayCoeff;
            if (params.sustain < silence && value < silence)
                reset();
            break;

        case Stage::release:
            value *= releaseCoeff;
            if (value < silence)
                reset();
            break;
    }
    return value;
}

void DecayEnvelope::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
}

void DecayEnvelope::reset()
{
    value = 0.0f;
}

void DecayEnvelope::setDecayMs (float decayMs)
{
    coeff = decayCoefficient (decayMs, sampleRate);
}

void DecayEnvelope::trigger()
{
    value = 1.0f;
}

float DecayEnvelope::next()
{
    const float out = value;
    value *= coeff;
    if (value < silence)
        value = 0.0f;
    return out;
}
}
