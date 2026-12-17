#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

namespace chopper
{
// 16 pads on MIDI notes C1 to D#2 (36 to 51), in Drum Rack order: pad 1 is C1, at the bottom left of the grid.
// Pads are numbered 0 to 15 in code and 1 to 16 on screen and in parameter names.
inline constexpr int numPads = 16;
inline constexpr int firstPadNote = 36;

// The pad a MIDI note plays, or -1 for notes outside C1 to D#2.
int padForNote (int midiNote);
// The note name Live shows for a pad's note, such as "C1" or "D#2".
juce::String noteNameForPad (int pad);

// The part of the sample a pad plays, in seconds from the start of the sample. Empty when end isn't after start.
struct Slice
{
    double start = 0.0;
    double end = 0.0;

    bool isEmpty() const { return ! (end > start); }
    double length() const { return isEmpty() ? 0.0 : end - start; }
};

using Slices = std::array<Slice, numPads>;

// Even chops from the start: pad n plays [(n - 1) * 0.5 s, n * 0.5 s), cut at the end of the sample. Pads that
// start past the end are empty.
inline constexpr double defaultSliceSeconds = 0.5;
Slices defaultSlices (double sampleLengthSeconds);

// One pad's sound, read from its host parameters.
struct PadSettings
{
    float pitch = 0.0f;       // semitones, -24 to +24
    float fine = 0.0f;        // cents, -100 to +100
    bool reverse = false;
    float volumeDb = 0.0f;    // minVolumeDb is silence
    float pan = 0.0f;         // -100 (left) to +100 (right)
    float fadeInMs = 2.0f;
    float fadeOutMs = 15.0f;  // one-shot: before the slice end; gate: the release after note-off
    bool highPass = false;
    float cutoff = 20000.0f;  // Hz
    float resonance = 0.0f;   // percent
    float velSens = 70.0f;    // percent
    bool gate = false;
    int chokeGroup = 0;       // 0 is off, 1 to 3 are A to C
};

inline constexpr float minVolumeDb = -60.0f;
inline constexpr float minCutoff = 20.0f;
inline constexpr float maxCutoff = 20000.0f;

// Host parameter IDs, such as "pad6_pitch". They are saved in Live sets and automation: never rename them.
namespace padParam
{
inline constexpr auto pitch = "pitch";
inline constexpr auto fine = "fine";
inline constexpr auto direction = "direction";
inline constexpr auto volume = "volume";
inline constexpr auto pan = "pan";
inline constexpr auto fadeIn = "fadeIn";
inline constexpr auto fadeOut = "fadeOut";
inline constexpr auto filterType = "filterType";
inline constexpr auto cutoff = "cutoff";
inline constexpr auto resonance = "resonance";
inline constexpr auto velSens = "velSens";
inline constexpr auto mode = "mode";
inline constexpr auto choke = "choke";
}

juce::String padParameterId (int pad, const char* name);

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

// Raw atomic pointers into the value tree, looked up once so the audio thread only does atomic loads.
class PadParameterReader
{
public:
    explicit PadParameterReader (juce::AudioProcessorValueTreeState&);
    void read (std::array<PadSettings, numPads>&) const noexcept;

private:
    struct Raw
    {
        std::atomic<float>* pitch;
        std::atomic<float>* fine;
        std::atomic<float>* direction;
        std::atomic<float>* volume;
        std::atomic<float>* pan;
        std::atomic<float>* fadeIn;
        std::atomic<float>* fadeOut;
        std::atomic<float>* filterType;
        std::atomic<float>* cutoff;
        std::atomic<float>* resonance;
        std::atomic<float>* velSens;
        std::atomic<float>* mode;
        std::atomic<float>* choke;
    };
    std::array<Raw, numPads> raw;
};
}
