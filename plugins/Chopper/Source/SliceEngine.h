#pragma once

#include "Pads.h"
#include "Sample.h"

namespace chopper
{
// Plays the pads' slices. Each pad is monophonic: a new hit fades its previous hit out over a couple of
// milliseconds. Different pads overlap freely, except that a hit on a pad in a choke group fades out the other
// playing pads of that group. Pitch changes speed (4-point Hermite resampling), each voice has its own state-
// variable filter, and fades shape the start and end. Runs on the audio thread: no locks or allocation.
class SliceEngine
{
public:
    // Two voices per pad, so every pad can fade out one hit while it plays the next.
    static constexpr int maxVoices = numPads * 2;
    static constexpr double cutFadeSeconds = 0.002; // retriggers and chokes
    static constexpr double endFadeSeconds = 0.002; // a gate-mode slice that runs out before note-off
    static constexpr double smoothingSeconds = 0.02;

    void prepare (double sampleRate) noexcept;

    // Starts a pad on the slice from firstSample to endSample (exclusive) of the sample's playback audio.
    // Velocity is 0 to 1. The settings are all the pads', for choke groups.
    void noteOn (int pad, float velocity, int firstSample, int endSample,
                 const std::array<PadSettings, numPads>& settings) noexcept;
    // Releases a gate-mode pad; one-shot pads ignore it.
    void noteOff (int pad, const std::array<PadSettings, numPads>& settings) noexcept;
    void stopAll() noexcept; // silent at once, e.g. when the sample is replaced

    // Adds the playing voices into the buffer, following the pads' current settings. A mono sample plays on
    // every channel.
    void render (const Sample&, juce::AudioBuffer<float>&, int startSample, int numSamples,
                 const std::array<PadSettings, numPads>& settings) noexcept;

    int getNumActiveVoices() const noexcept;
    bool isPadPlaying (int pad) const noexcept; // sounding and not fading out from a cut

    // Linear gains for the left and right channels: equal at the centre and unchanged on the louder side.
    static std::pair<float, float> panGains (float pan) noexcept;
    // Velocity (0 to 1) to gain, with sensitivity in percent: 0 % ignores velocity, 100 % follows it fully.
    static float velocityGain (float velocity, float velSensPercent) noexcept;
    static double pitchRatio (const PadSettings&) noexcept;

private:
    struct Filter
    {
        float ic1 = 0.0f, ic2 = 0.0f;
    };

    struct Voice
    {
        bool active = false;
        int pad = 0;
        uint64_t startOrder = 0;
        int first = 0, length = 0; // slice in playback samples
        double offset = 0.0;       // into the slice, in source samples
        int played = 0;            // output samples since the start
        float velocityGain = 1.0f;
        bool released = false;
        int releaseRemaining = 0, releaseLength = 0; // the length is 0 until the release starts
        int cutRemaining = -1;     // -1 while not cut
        juce::SmoothedValue<float> leftGain, rightGain;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> cutoff;
        std::array<Filter, 2> filters;
        float lastCutoff = -1.0f, lastResonance = -1.0f;
        float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 0.0f;
    };

    void cut (Voice&) noexcept;
    void updateTargets (Voice&, const PadSettings&, bool jump) noexcept;
    void renderVoice (Voice&, const Sample&, juce::AudioBuffer<float>&, int startSample, int numSamples,
                      const PadSettings&) noexcept;
    float clampCutoff (float hz) const noexcept;

    double sampleRate = 44100.0;
    int cutFadeLength = 88;
    int endFadeLength = 88;
    uint64_t nextStartOrder = 0;
    std::array<Voice, maxVoices> voices;
};
}
