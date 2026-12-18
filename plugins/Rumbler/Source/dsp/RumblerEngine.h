#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "dsp/Glide.h"
#include "dsp/Layers.h"
#include "dsp/MonoNoteTracker.h"
#include "dsp/Params.h"

namespace rumbler
{
// The whole synth, mono, with no plug-in wrapper: MIDI-style note events in, one mono signal out.
//
// Signal flow: Squelch + Body (each with its mixer level) -> drive -> + Sub (with its level) -> Output level.
// The drive stage is a pass-through until MTU-89 adds it; the Sub joins after it so the low end stays clean.
//
// Real-time safe: no allocation or locks after prepare().
class RumblerEngine
{
public:
    // Headroom so the three layers at full level don't clip the output.
    static constexpr float outputTrim = 0.5f;

    void prepare (double sampleRate);
    void setParams (const RumblerParams&);

    void noteOn (int note, int velocity);
    void noteOff (int note);
    // MIDI pitch wheel position, 0..16383 with 8192 at the centre.
    void pitchWheel (int value);
    // All Notes Off (CC 123): release every note, letting the releases ring.
    void allNotesOff();
    // All Sound Off (CC 120): silence at once, with no release.
    void allSoundOff();

    void render (float* output, int numSamples);

    bool isActive() const { return squelch.isActive() || body.isActive() || sub.isActive(); }

    // For tests and the UI.
    const MonoNoteTracker& getTracker() const { return tracker; }
    const Glide& getGlide() const { return glide; }
    const SquelchLayer& getSquelch() const { return squelch; }
    double getCurrentPitch() const { return glide.getCurrent() + bendSemitones.getCurrentValue(); }

private:
    void apply (const NoteDecision&);
    void moveTo (int note, bool withGlide);
    void setVelocity (int velocity, bool accent);
    void snapMixer();

    RumblerParams params;
    MonoNoteTracker tracker;
    Glide glide;
    SquelchLayer squelch;
    BodyLayer body;
    SubLayer sub;

    juce::SmoothedValue<float> squelchGain;
    juce::SmoothedValue<float> bodyGain;
    juce::SmoothedValue<float> subGain;
    juce::SmoothedValue<float> outputGain;
    juce::SmoothedValue<float> velocityGain;
    juce::SmoothedValue<float> bendSemitones;
    float bendPosition = 0.0f; // -1..1
    bool hasPlayed = false;
};
}
