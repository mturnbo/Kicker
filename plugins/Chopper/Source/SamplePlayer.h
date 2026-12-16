#pragma once

#include "Sample.h"

namespace chopper
{
// Plays one sample from a position to its end. Retriggering or stopping fades the previous sound out over a
// couple of milliseconds instead of cutting it, and starting mid-sample fades in, so there's no click. Runs on the
// audio thread: no locks or allocation.
class SamplePlayer
{
public:
    void prepare (double sampleRate) noexcept;
    void start (float gain, int position = 0) noexcept; // fades in when the position isn't the start
    void stop() noexcept;     // fades out
    void stopNow() noexcept;  // silent at once, e.g. when the sample is replaced

    // Adds the sample into the buffer. A mono sample plays on every channel.
    void render (const Sample&, juce::AudioBuffer<float>&, int startSample, int numSamples) noexcept;

    bool isPlaying() const noexcept { return main.active; }
    int getPosition() const noexcept { return main.position; }
    float getGain() const noexcept { return main.gain; }

    static constexpr double fadeSeconds = 0.002;

private:
    struct Voice
    {
        bool active = false;
        int position = 0;
        float gain = 1.0f;
        int fadeRemaining = -1; // -1 while not fading out
        int fadeInRemaining = 0;
    };

    void renderVoice (Voice&, const Sample&, juce::AudioBuffer<float>&, int startSample, int numSamples) noexcept;
    void beginFade (Voice& from) noexcept;

    int fadeLength = 88;
    Voice main;
    Voice fading;
};
}
