#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "dsp/Filters.h"
#include "dsp/Params.h"

namespace rumbler
{
// The drive stage: a tanh saturation that fades in with Amount, a 12 dB lowpass (Tone) on the driven signal,
// and a dry/driven Mix. Amount, Tone and Mix are smoothed. Mix at 0 passes the input through untouched.
class Drive
{
public:
    void prepare (double sampleRate);
    void setParams (const DriveParams&);
    float process (float input);
    // Clears the Tone filter (All Sound Off).
    void reset() { tone.reset(); }

private:
    void snap();

    DriveParams params;
    StateVariableFilter tone;
    juce::SmoothedValue<float> amount;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> toneHz;
    juce::SmoothedValue<float> mix;
    bool primed = false;
};

// The saturation curve alone, amount 0..1: a blend from the clean signal (amount 0) to tanh with up to
// +24 dB of drive into it (amount 1), with make-up that keeps a loud signal near its level.
float driveShape (float x, float amount);
}
