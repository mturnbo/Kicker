#include "dsp/KickVoice.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace kicker
{
namespace
{
constexpr float attackMs = 0.5f;
constexpr float retriggerFadeMs = 2.0f;
constexpr float outputTrim = 0.891f; // -1 dB headroom after the shaper
constexpr float silenceDb = -100.0f;
constexpr uint32_t noiseSeed = 0x9e3779b9u;
constexpr float smoothingMs = 10.0f;

float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

// The tail decays at Tail Decay, or at Decay if that is slower, so turning the tail on never shortens the kick.
float tailDecayTimeMs (const KickParams& p) { return std::max (p.tailDecayMs, std::max (p.decayMs, 1.0f)); }

// Point in the decay (ms after Hold) where the body reaches the tail level.
float tailStartMs (float tailDb, const KickParams& p) { return -tailDb * std::max (p.decayMs, 1.0f) / 60.0f; }

float nextNoise (uint32_t& state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<float> (state) / 2147483648.0f - 1.0f;
}
}

void KickVoice::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    current = {};
    tail = {};
    tailFadeRemaining = 0;
    tailFadeLength = std::max (1, static_cast<int> (retriggerFadeMs * 0.001 * sampleRate));
    smoothingCoeff = 1.0f - std::exp (-1000.0f / (smoothingMs * static_cast<float> (sampleRate)));

    // Snap to the current values; the first setParams after prepare snaps again instead of gliding.
    levelGainTarget = dbToGain (params.levelDb);
    smoothed = { params.drive, params.toneHz, levelGainTarget };
    smoothedPrimed = false;
}

void KickVoice::setParams (const KickParams& newParams)
{
    params = newParams;
    levelGainTarget = dbToGain (params.levelDb);

    if (! smoothedPrimed)
    {
        smoothed = { params.drive, params.toneHz, levelGainTarget };
        smoothedPrimed = true;
    }
}

void KickVoice::trigger (int midiVelocity)
{
    if (current.active)
    {
        tail = current;
        tailFadeRemaining = tailFadeLength;
    }

    const float velocity = std::clamp (midiVelocity, 0, 127) / 127.0f;
    current = {};
    current.active = true;
    current.latched = params;
    current.velocityGain = 1.0f - params.velocitySensitivity * (1.0f - velocity);
    current.noiseState = noiseSeed;
    if (tailIsOn (params))
        current.tailDb = 20.0f * std::log10 (std::min (params.tailLevel, 1.0f));
}

void KickVoice::render (float* output, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
        output[i] = renderSample();
}

float KickVoice::renderSample()
{
    smoothed.drive += smoothingCoeff * (params.drive - smoothed.drive);
    smoothed.toneHz += smoothingCoeff * (params.toneHz - smoothed.toneHz);
    smoothed.levelGain += smoothingCoeff * (levelGainTarget - smoothed.levelGain);

    float out = 0.0f;

    if (current.active)
        out += renderHit (current);

    if (tail.active)
    {
        const float fade = static_cast<float> (tailFadeRemaining) / static_cast<float> (tailFadeLength);
        out += renderHit (tail) * fade;
        if (--tailFadeRemaining <= 0)
            tail.active = false;
    }

    return out;
}

float KickVoice::renderHit (Hit& hit)
{
    const KickParams& p = hit.latched;
    const float sr = static_cast<float> (sampleRate);
    const float tMs = static_cast<float> (hit.samples) * 1000.0f / sr;

    // Body: pitch falls exponentially (in octaves) from Tune + Sweep to Tune.
    const float pitchEnv = std::exp (-tMs / std::max (p.sweepTimeMs, 0.1f));
    const float freq = p.tuneHz * std::exp2 (p.sweepSemitones / 12.0f * pitchEnv);

    const float phase = static_cast<float> (hit.phase);
    const float sine = std::sin (2.0f * std::numbers::pi_v<float> * phase);
    const float triangle = 4.0f * std::abs (std::fmod (phase + 0.75f, 1.0f) - 0.5f) - 1.0f;
    const float body = sine + p.shape * (triangle - sine);

    hit.phase += freq / sr;
    hit.phase -= std::floor (hit.phase);

    // Amp envelope: short linear attack, full level until Hold (counted from note-on), then an
    // exponential decay of 60 dB over Decay. With Tail on, once the level falls to the tail level it
    // carries on at the slower Tail Decay rate; the switch is in dB, so the level stays continuous and
    // only the slope changes. Hold and Tail only shape the amp; the pitch sweep is unchanged.
    const float attack = std::min (1.0f, tMs / attackMs);
    const float decayTMs = std::max (0.0f, tMs - p.holdMs);
    float ampDb = -60.0f * decayTMs / std::max (p.decayMs, 1.0f);
    if (tailIsOn (p) && ampDb < hit.tailDb)
        ampDb = hit.tailDb - 60.0f * (decayTMs - tailStartMs (hit.tailDb, p)) / tailDecayTimeMs (p);
    const float amp = attack * dbToGain (ampDb);

    // Click: seeded noise through a 2-pole high-pass, decaying ~35 dB over Click Length.
    const float clickEnv = std::exp (-4.0f * tMs / std::max (p.clickLengthMs, 0.1f));
    float click = 0.0f;
    if (p.clickLevel > 0.0f)
    {
        const float cutoff = std::min (p.clickToneHz, 0.45f * sr);
        const float g = std::tan (std::numbers::pi_v<float> * cutoff / sr);
        const float k = std::numbers::sqrt2_v<float>;
        const float noise = nextNoise (hit.noiseState);
        const float high = (noise - (k + g) * hit.clickBand - hit.clickLow) / (1.0f + g * (g + k));
        const float band = g * high + hit.clickBand;
        const float low = g * band + hit.clickLow;
        hit.clickBand = g * high + band;
        hit.clickLow = g * band + low;
        click = high * clickEnv * p.clickLevel;
    }

    float y = shape (attack * click + amp * body);

    // Tone: one-pole low-pass. Impulse-invariant coefficient so the step response never overshoots.
    const float toneCutoff = std::min (smoothed.toneHz, 0.45f * sr);
    const float toneCoeff = 1.0f - std::exp (-2.0f * std::numbers::pi_v<float> * toneCutoff / sr);
    hit.toneState += toneCoeff * (y - hit.toneState);
    y = hit.toneState;

    ++hit.samples;
    if (ampDb < silenceDb && clickEnv < dbToGain (silenceDb))
        hit.active = false;

    return y * smoothed.levelGain * hit.velocityGain;
}

float KickVoice::shape (float x) const
{
    const float gain = 1.0f + 9.0f * std::clamp (smoothed.drive, 0.0f, 1.0f);

    switch (params.driveMode)
    {
        case DriveMode::soft:
            return outputTrim * std::tanh (gain * x) / std::tanh (gain);
        case DriveMode::hard:
            return outputTrim * std::clamp (gain * x, -1.0f, 1.0f);
        case DriveMode::fold:
            return outputTrim * std::sin (0.5f * std::numbers::pi_v<float> * gain * x);
    }

    return x;
}

namespace
{
// Time from note-on until the amp envelope is dbDown below full level.
float ampTimeToMs (const KickParams& p, float dbDown)
{
    const float bodyMs = p.holdMs + std::max (p.decayMs, 1.0f) * dbDown / 60.0f;
    if (! tailIsOn (p))
        return bodyMs;

    const float tailDb = 20.0f * std::log10 (std::min (p.tailLevel, 1.0f));
    if (tailDb <= -dbDown) // the body is that far down before the tail takes over
        return bodyMs;
    return p.holdMs + tailStartMs (tailDb, p) + (dbDown + tailDb) / 60.0f * tailDecayTimeMs (p);
}
}

float envelopeLengthMs (const KickParams& p)
{
    return ampTimeToMs (p, 60.0f);
}

float ampEnvelopeDb (const KickParams& p, float tMs)
{
    // Same steps as renderHit, with the tail level worked out here rather than at trigger.
    const float decayTMs = std::max (0.0f, tMs - p.holdMs);
    float ampDb = -60.0f * decayTMs / std::max (p.decayMs, 1.0f);
    if (tailIsOn (p))
    {
        const float tailDb = 20.0f * std::log10 (std::min (p.tailLevel, 1.0f));
        if (ampDb < tailDb)
            ampDb = tailDb - 60.0f * (decayTMs - tailStartMs (tailDb, p)) / tailDecayTimeMs (p);
    }
    return ampDb;
}

float tailTakeoverMs (const KickParams& p)
{
    if (! tailIsOn (p))
        return -1.0f;
    const float tailDb = 20.0f * std::log10 (std::min (p.tailLevel, 1.0f));
    return p.holdMs + tailStartMs (tailDb, p);
}

float hitLengthMs (const KickParams& p)
{
    // The voice stops once both the amp and the click envelope are below silenceDb.
    const float clickMs = std::max (p.clickLengthMs, 0.1f) * std::log (dbToGain (-silenceDb)) / 4.0f;
    return std::max (ampTimeToMs (p, -silenceDb), clickMs);
}

std::vector<float> renderKick (const KickParams& params, double sampleRate, int numSamples)
{
    KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (params);
    voice.trigger (127);

    std::vector<float> out (static_cast<size_t> (std::max (numSamples, 0)));
    voice.render (out.data(), static_cast<int> (out.size()));
    return out;
}
}
