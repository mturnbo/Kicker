#include "dsp/Layers.h"

#include <algorithm>
#include <cmath>

namespace rumbler
{
namespace
{
constexpr double smoothingSeconds = 0.02;
constexpr float maxCutoffHz = 20000.0f;

// The Squelch amp envelope: a quick attack, a decay to silence over Amp Decay while the note is held,
// and a short release when it ends.
constexpr float squelchAttackMs = 3.0f;
constexpr float squelchReleaseMs = 8.0f;

float clampCutoff (float hz) { return std::clamp (hz, 20.0f, maxCutoffHz); }
}

// Squelch ------------------------------------------------------------------------------------------------

void SquelchLayer::prepare (double sampleRate)
{
    osc.prepare (sampleRate);
    filter.prepare (sampleRate);
    filterEnv.prepare (sampleRate);
    accentEnv.prepare (sampleRate);
    accentEnv.setDecayMs (accentDecayMs);
    amp.prepare (sampleRate);
    cutoff.reset (sampleRate, smoothingSeconds);
    resonance.reset (sampleRate, smoothingSeconds);
    envMod.reset (sampleRate, smoothingSeconds);
    accented = false;
    setParams (params);
    snapSmoothers();
}

void SquelchLayer::snapSmoothers()
{
    cutoff.setCurrentAndTargetValue (clampCutoff (params.cutoffHz));
    resonance.setCurrentAndTargetValue (params.resonance);
    envMod.setCurrentAndTargetValue (params.envMod);
}

void SquelchLayer::setParams (const SquelchParams& newParams)
{
    params = newParams;
    filterEnv.setDecayMs (params.decayMs);
    amp.setParams ({ squelchAttackMs, params.ampDecayMs, 0.0f, squelchReleaseMs });

    // A silent layer jumps to its new settings, so the next note starts from them.
    if (! amp.isActive())
    {
        snapSmoothers();
        return;
    }
    cutoff.setTargetValue (clampCutoff (params.cutoffHz));
    resonance.setTargetValue (params.resonance);
    envMod.setTargetValue (params.envMod);
}

void SquelchLayer::noteStart (bool accent)
{
    accented = accent;
    filterEnv.trigger();
    if (accent)
        accentEnv.trigger();
    amp.noteOn();
}

void SquelchLayer::noteSlide (bool accent)
{
    if (accent && ! accented)
        accentEnv.trigger();
    accented = accent;
}

void SquelchLayer::noteRelease()
{
    amp.noteOff();
}

void SquelchLayer::stop()
{
    amp.reset();
    filterEnv.reset();
    accentEnv.reset();
    filter.reset();
    accented = false;
}

float SquelchLayer::render (double note, float cutoffOctaves)
{
    if (! amp.isActive())
        return 0.0f;

    osc.setFrequency (noteToHz (note + static_cast<double> (params.tuneSemitones)));
    const float input = osc.next (params.wave == SquelchWave::saw ? Waveform::saw : Waveform::square);

    const float accentAmount = accented ? params.accent : 0.0f;
    const float accentSweep = accentEnv.next();
    const float octaves = envMod.getNextValue() * filterEnv.next() * envModOctaves
                        + accentAmount * accentSweep * accentOctaves + cutoffOctaves;
    const float hz = std::min (cutoff.getNextValue() * std::exp2 (octaves), maxCutoffHz);
    filter.setParams (hz, std::min (1.0f, resonance.getNextValue() + accentAmount * accentResonance));

    const float gain = amp.next() * (1.0f + accentAmount * accentLevel);
    return filter.process (input) * gain;
}

// Body ---------------------------------------------------------------------------------------------------

void BodyLayer::prepare (double sampleRate)
{
    osc1.prepare (sampleRate);
    osc2.prepare (sampleRate);
    // Start the two oscillators apart so they don't begin phase-locked.
    osc2.reset (0.37);
    filter.prepare (sampleRate);
    filterEnv.prepare (sampleRate);
    amp.prepare (sampleRate);
    for (auto* smoother : { &resonance, &envAmount, &oscMix, &pulseWidth })
        smoother->reset (sampleRate, smoothingSeconds);
    cutoff.reset (sampleRate, smoothingSeconds);
    setParams (params);
    snapSmoothers();
}

void BodyLayer::snapSmoothers()
{
    cutoff.setCurrentAndTargetValue (clampCutoff (params.cutoffHz));
    resonance.setCurrentAndTargetValue (params.resonance);
    envAmount.setCurrentAndTargetValue (params.envAmount);
    oscMix.setCurrentAndTargetValue (params.oscMix);
    pulseWidth.setCurrentAndTargetValue (params.pulseWidth);
}

void BodyLayer::setParams (const BodyParams& newParams)
{
    params = newParams;
    filterEnv.setParams (params.filterEnv);
    amp.setParams (params.ampEnv);

    if (! amp.isActive())
    {
        snapSmoothers();
        return;
    }
    cutoff.setTargetValue (clampCutoff (params.cutoffHz));
    resonance.setTargetValue (params.resonance);
    envAmount.setTargetValue (params.envAmount);
    oscMix.setTargetValue (params.oscMix);
    pulseWidth.setTargetValue (params.pulseWidth);
}

void BodyLayer::noteStart()
{
    filterEnv.noteOn();
    amp.noteOn();
}

void BodyLayer::noteRelease()
{
    filterEnv.noteOff();
    amp.noteOff();
}

void BodyLayer::stop()
{
    filterEnv.reset();
    amp.reset();
    filter.reset();
}

float BodyLayer::render (double note, float cutoffOctaves, float pulseWidthOffset)
{
    if (! amp.isActive())
        return 0.0f;

    osc1.setFrequency (noteToHz (note));
    osc2.setFrequency (noteToHz (note + static_cast<double> (params.osc2Semitones) + params.osc2Cents / 100.0));

    const float width = std::clamp (pulseWidth.getNextValue() + pulseWidthOffset, 0.05f, 0.95f);
    const float mix = oscMix.getNextValue();
    const float input = (1.0f - mix) * osc1.next (params.osc1, width) + mix * osc2.next (params.osc2, width);

    const float octaves = envAmount.getNextValue() * filterEnv.next() * envOctaves + cutoffOctaves;
    const float hz = std::min (cutoff.getNextValue() * std::exp2 (octaves), maxCutoffHz);
    filter.setParams (params.filterMode, hz, resonance.getNextValue());
    return filter.process (input) * amp.next();
}

// Sub ----------------------------------------------------------------------------------------------------

float subSaturate (float x, float drive)
{
    // tanh (k x) / tanh (k) tends to x as k falls to 0, so the curve starts from a straight line.
    const float k = 6.0f * std::clamp (drive, 0.0f, 1.0f);
    if (k < 1.0e-3f)
        return x;
    return std::tanh (k * x) / std::tanh (k);
}

void SubLayer::prepare (double sampleRate)
{
    osc.prepare (sampleRate);
    lowCut.prepare (sampleRate);
    env.prepare (sampleRate);
    drive.reset (sampleRate, smoothingSeconds);
    setParams (params);
    snapSmoothers();
    updateLowCut();
}

void SubLayer::snapSmoothers()
{
    drive.setCurrentAndTargetValue (params.drive);
}

void SubLayer::updateLowCut()
{
    appliedLowCut = params.lowCut;
    lowCut.setParams (appliedLowCut == LowCut::hz30 ? 30.0f : 20.0f, 0.7071f);
}

void SubLayer::setParams (const SubParams& newParams)
{
    params = newParams;
    env.setParams (params.env);
    if (params.lowCut != appliedLowCut)
        updateLowCut();

    if (! env.isActive())
        snapSmoothers();
    else
        drive.setTargetValue (params.drive);
}

void SubLayer::noteStart()
{
    env.noteOn();
}

void SubLayer::noteRelease()
{
    env.noteOff();
}

void SubLayer::stop()
{
    env.reset();
    lowCut.reset();
}

float SubLayer::render (double note)
{
    if (! env.isActive())
        return 0.0f;

    osc.setFrequency (noteToHz (note + 12.0 * params.octave));
    const float wave = params.wave == SubWave::sine ? osc.nextSine() : osc.nextTriangle();
    float out = subSaturate (wave, drive.getNextValue());

    // The filter runs either way so switching the low cut on doesn't start from a cold state.
    const float filtered = lowCut.process (out).highPass;
    if (appliedLowCut != LowCut::off)
        out = filtered;

    return out * env.next();
}
}
