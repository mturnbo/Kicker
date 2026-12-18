#pragma once

#include "dsp/Params.h"

namespace rumbler
{
// ADSR with a linear attack and exponential decay and release (each falls 60 dB over its time).
// A retrigger starts the attack from the current level, so it never clicks.
class Adsr
{
public:
    enum class Stage
    {
        idle,
        attack,
        decay,
        release
    };

    void prepare (double sampleRate);
    void reset();
    void setParams (const AdsrParams& params);
    void noteOn();
    void noteOff();
    float next();

    float getValue() const { return value; }
    Stage getStage() const { return stage; }
    bool isActive() const { return stage != Stage::idle; }

private:
    double sampleRate = 44100.0;
    AdsrParams params;
    Stage stage = Stage::idle;
    float value = 0.0f;
    float attackStep = 1.0f;
    float decayCoeff = 0.0f;
    float releaseCoeff = 0.0f;
};

// A decay from 1 to 0 (60 dB over its time), restarted by each trigger: the Squelch filter and accent envelopes.
class DecayEnvelope
{
public:
    void prepare (double sampleRate);
    void reset();
    void setDecayMs (float decayMs);
    void trigger();
    float next();
    float getValue() const { return value; }

private:
    double sampleRate = 44100.0;
    float value = 0.0f;
    float coeff = 0.0f;
};

// Below this an envelope counts as finished and snaps to 0, so nothing decays into denormals.
inline constexpr float envelopeSilence = 1.0e-5f;

// Per-sample coefficient for an exponential fall of 60 dB over timeMs.
float decayCoefficient (float timeMs, double sampleRate);

// How long a release set to releaseMs actually runs from full level until the envelope goes idle: it falls
// 60 dB over releaseMs and stops at envelopeSilence (-100 dB), so 5/3 of the set time.
float releaseLengthMs (float releaseMs);
}
