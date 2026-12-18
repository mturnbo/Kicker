#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "dsp/Envelopes.h"
#include "dsp/Filters.h"
#include "dsp/Oscillator.h"
#include "dsp/Params.h"

namespace rumbler
{
// The three layers. Each follows the mono voice: start retriggers its envelopes, slide changes only the
// pitch (which the engine passes to render), release releases. render() returns one mono sample, before
// the mixer's level and mute.
//
// Cutoff, resonance, envelope amounts, osc mix, pulse width and drive are smoothed (~20 ms); waveforms,
// filter type and envelope times apply at once.

class SquelchLayer
{
public:
    static constexpr float envModOctaves = 4.5f;   // Env Mod at 100 % sweeps the cutoff this far up
    static constexpr float accentOctaves = 2.5f;   // extra sweep on an accented note at Accent 100 %
    static constexpr float accentResonance = 0.3f; // extra resonance at Accent 100 % (capped at the maximum)
    static constexpr float accentLevel = 0.8f;     // extra gain at Accent 100 % (about +5 dB)
    static constexpr float accentDecayMs = 200.0f;

    void prepare (double sampleRate);
    void setParams (const SquelchParams&);
    void noteStart (bool accent);
    // A slide into an accented note from an unaccented one starts the accent sweep; the amp and filter
    // envelopes carry on.
    void noteSlide (bool accent);
    void noteRelease();
    // Silences the layer at once: envelopes and filter state cleared (All Sound Off).
    void stop();
    // cutoffOctaves: modulation (LFO, mod wheel) added to the cutoff, in octaves.
    float render (double note, float cutoffOctaves = 0.0f);
    bool isActive() const { return amp.isActive(); }
    bool isAccented() const { return accented; }
    float getAccentSweep() const { return accentEnv.getValue(); }
    float getFilterSweep() const { return filterEnv.getValue(); }

private:
    void snapSmoothers();

    SquelchParams params;
    Oscillator osc;
    LadderFilter filter;
    DecayEnvelope filterEnv;
    DecayEnvelope accentEnv;
    Adsr amp;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff;
    juce::SmoothedValue<float> resonance;
    juce::SmoothedValue<float> envMod;
    bool accented = false;
};

class BodyLayer
{
public:
    static constexpr float envOctaves = 5.0f; // Env Amt at ±100 % sweeps the cutoff this far

    void prepare (double sampleRate);
    void setParams (const BodyParams&);
    void noteStart();
    void noteRelease();
    void stop();
    // cutoffOctaves: modulation added to the cutoff, in octaves; pulseWidthOffset: added to the pulse width
    // (the sum is kept within 5..95 %).
    float render (double note, float cutoffOctaves = 0.0f, float pulseWidthOffset = 0.0f);
    bool isActive() const { return amp.isActive(); }

private:
    void snapSmoothers();

    BodyParams params;
    Oscillator osc1;
    Oscillator osc2;
    MultimodeFilter filter;
    Adsr filterEnv;
    Adsr amp;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff;
    juce::SmoothedValue<float> resonance;
    juce::SmoothedValue<float> envAmount;
    juce::SmoothedValue<float> oscMix;
    juce::SmoothedValue<float> pulseWidth;
};

class SubLayer
{
public:
    void prepare (double sampleRate);
    void setParams (const SubParams&);
    void noteStart();
    void noteRelease();
    void stop();
    float render (double note);
    bool isActive() const { return env.isActive(); }

private:
    void snapSmoothers();
    void updateLowCut();

    SubParams params;
    LowCut appliedLowCut = LowCut::off;
    Oscillator osc;
    StateVariableFilter lowCut;
    Adsr env;
    juce::SmoothedValue<float> drive;
};

// Soft saturation for the Sub: tanh, normalised so a full-scale wave stays at full scale. drive 0..1;
// at 0 the wave passes unchanged, and the curve bends further as Drive rises.
float subSaturate (float x, float drive);
}
