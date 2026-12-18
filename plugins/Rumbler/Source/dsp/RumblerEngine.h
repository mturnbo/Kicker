#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "dsp/Drive.h"
#include "dsp/Glide.h"
#include "dsp/Layers.h"
#include "dsp/Lfo.h"
#include "dsp/MonoNoteTracker.h"
#include "dsp/Params.h"

namespace rumbler
{
// The whole synth, mono, with no plug-in wrapper: MIDI-style note events in, one mono signal out.
//
// Signal flow: Squelch + Body (each with its mixer level) -> drive -> + Sub (with its level) -> Output level.
// The Sub joins after the drive so the low end stays clean, unless Sub Thru sends it through the drive too.
// One LFO and the mod wheel modulate the layers per sample.
//
// Real-time safe: no allocation or locks after prepare().
class RumblerEngine
{
public:
    // Headroom so the three layers at full level don't clip the output.
    static constexpr float outputTrim = 0.5f;

    // Modulation ranges at 100 % LFO depth (or full mod wheel).
    static constexpr float lfoCutoffOctaves = 3.0f;
    static constexpr float lfoPitchSemitones = 12.0f;
    static constexpr float lfoPulseWidth = 0.45f;
    static constexpr float wheelCutoffOctaves = 3.0f;

    // Each layer's signal after its level and mute, for the scope. Any pointer may be null.
    struct LayerOutputs
    {
        float* squelch = nullptr;
        float* body = nullptr;
        float* sub = nullptr;
    };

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
    // Mod wheel (CC 1), 0..127.
    void modWheel (int value);
    // Host tempo, for the synced LFO. Ignored when not positive.
    void setTempo (double bpm);

    void render (float* output, int numSamples);
    void render (float* output, int numSamples, const LayerOutputs& layers);

    bool isActive() const { return squelch.isActive() || body.isActive() || sub.isActive(); }

    // For tests and the UI.
    const MonoNoteTracker& getTracker() const { return tracker; }
    const Glide& getGlide() const { return glide; }
    const SquelchLayer& getSquelch() const { return squelch; }
    double getCurrentPitch() const { return glide.getCurrent() + bendSemitones.getCurrentValue(); }
    // The note sounding or last played (-1 before the first), and whether it arrived by a slide.
    int getLastNote() const { return lastNote; }
    bool isSliding() const { return sliding; }
    float getLfoValue() const { return lfoValue; }
    const Lfo& getLfo() const { return lfo; }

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
    Drive drive;
    Lfo lfo;

    juce::SmoothedValue<float> squelchGain;
    juce::SmoothedValue<float> bodyGain;
    juce::SmoothedValue<float> subGain;
    juce::SmoothedValue<float> outputGain;
    juce::SmoothedValue<float> velocityGain;
    juce::SmoothedValue<float> bendSemitones;
    juce::SmoothedValue<float> lfoDepth;
    juce::SmoothedValue<float> wheel;
    float bendPosition = 0.0f; // -1..1
    double tempoBpm = 120.0;
    float lfoValue = 0.0f;
    int lastNote = -1;
    bool sliding = false;
    bool hasPlayed = false;
};
}
