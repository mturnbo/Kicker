#pragma once

#include <cmath>

namespace rumbler
{
enum class Waveform
{
    saw,
    square,
    pulse,
    triangle
};

enum class SquelchWave
{
    saw,
    square
};

enum class FilterMode
{
    lp12,
    lp24,
    bandPass,
    highPass
};

enum class SubWave
{
    sine,
    triangle
};

enum class LowCut
{
    off,
    hz20,
    hz30
};

enum class GlideMode
{
    legato, // glide only on slides (overlapping notes)
    always  // glide on every note after the first
};

struct AdsrParams
{
    float attackMs = 2.0f;
    float decayMs = 400.0f;
    float sustain = 0.8f; // 0..1
    float releaseMs = 150.0f;
};

// Levels at or below this are off ("-inf dB").
inline constexpr float minLevelDb = -60.0f;

struct SquelchParams
{
    SquelchWave wave = SquelchWave::saw;
    float tuneSemitones = 0.0f;
    float cutoffHz = 420.0f;
    float resonance = 0.7f;  // 0..1, stops short of self-oscillation
    float envMod = 0.6f;     // 0..1
    float decayMs = 280.0f;  // filter envelope
    float accent = 0.7f;     // 0..1
    float ampDecayMs = 1200.0f;
    float levelDb = -3.0f;
    bool mute = false;
};

struct BodyParams
{
    Waveform osc1 = Waveform::saw;
    Waveform osc2 = Waveform::pulse;
    float osc2Semitones = 0.0f;
    float osc2Cents = 7.0f;
    float oscMix = 0.5f;     // 0 = Osc 1 only, 1 = Osc 2 only
    float pulseWidth = 0.5f; // 0.05..0.95
    FilterMode filterMode = FilterMode::lp24;
    float cutoffHz = 1800.0f;
    float resonance = 0.2f;  // 0..1
    float envAmount = 0.45f; // -1..1
    AdsrParams filterEnv { 5.0f, 400.0f, 0.3f, 250.0f };
    AdsrParams ampEnv { 2.0f, 500.0f, 0.8f, 150.0f };
    float levelDb = -6.0f;
    bool mute = false;
};

struct SubParams
{
    SubWave wave = SubWave::sine;
    int octave = -1; // 0 or -1
    AdsrParams env { 3.0f, 400.0f, 0.9f, 150.0f };
    float drive = 0.1f; // 0..1
    LowCut lowCut = LowCut::hz20;
    float levelDb = -2.0f;
    bool mute = false;
};

struct VoiceParams
{
    float glideMs = 60.0f;
    GlideMode glideMode = GlideMode::legato;
    int accentThreshold = 100;      // MIDI velocity at or above which a note is accented
    float bendRangeSemitones = 2.0f;
    float velocityAmount = 0.5f;    // 0 = velocity ignored, 1 = full range
};

struct RumblerParams
{
    SquelchParams squelch;
    BodyParams body;
    SubParams sub;
    VoiceParams voice;
    float outputLevelDb = 0.0f;
};

inline float levelDbToGain (float db, bool mute)
{
    if (mute || db <= minLevelDb)
        return 0.0f;
    return std::pow (10.0f, db / 20.0f);
}
}
