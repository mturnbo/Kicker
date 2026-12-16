#include "SamplePlayer.h"

namespace chopper
{
void SamplePlayer::prepare (double sampleRate) noexcept
{
    fadeLength = juce::jmax (1, static_cast<int> (fadeSeconds * sampleRate));
    stopNow();
}

void SamplePlayer::start (float gain, int position) noexcept
{
    beginFade (main);
    main = Voice {};
    main.active = true;
    main.gain = gain;
    main.position = juce::jmax (0, position);
    main.fadeInRemaining = position > 0 ? fadeLength : 0;
}

void SamplePlayer::stop() noexcept
{
    beginFade (main);
    main = Voice {};
}

void SamplePlayer::stopNow() noexcept
{
    main = Voice {};
    fading = Voice {};
}

void SamplePlayer::beginFade (Voice& from) noexcept
{
    if (! from.active)
        return;
    fading = from;
    fading.fadeRemaining = fadeLength;
}

void SamplePlayer::render (const Sample& sample, juce::AudioBuffer<float>& buffer, int startSample, int numSamples) noexcept
{
    renderVoice (fading, sample, buffer, startSample, numSamples);
    renderVoice (main, sample, buffer, startSample, numSamples);
}

void SamplePlayer::renderVoice (Voice& voice, const Sample& sample, juce::AudioBuffer<float>& buffer, int startSample, int numSamples) noexcept
{
    if (! voice.active)
        return;

    const auto& audio = sample.playback;
    const int sourceChannels = audio.getNumChannels();
    int count = juce::jmin (numSamples, audio.getNumSamples() - voice.position);
    if (voice.fadeRemaining >= 0)
        count = juce::jmin (count, voice.fadeRemaining);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const float* source = audio.getReadPointer (juce::jmin (channel, sourceChannels - 1), voice.position);
        float* dest = buffer.getWritePointer (channel, startSample);
        const float step = voice.gain / static_cast<float> (fadeLength);
        if (voice.fadeRemaining >= 0)
        {
            float gain = step * static_cast<float> (voice.fadeRemaining);
            for (int i = 0; i < count; ++i, gain -= step)
                dest[i] += source[i] * gain;
        }
        else if (voice.fadeInRemaining > 0)
        {
            const int ramp = juce::jmin (count, voice.fadeInRemaining);
            const int done = fadeLength - voice.fadeInRemaining;
            for (int i = 0; i < ramp; ++i)
                dest[i] += source[i] * step * static_cast<float> (done + i);
            juce::FloatVectorOperations::addWithMultiply (dest + ramp, source + ramp, voice.gain, count - ramp);
        }
        else
        {
            juce::FloatVectorOperations::addWithMultiply (dest, source, voice.gain, count);
        }
    }

    voice.position += count;
    voice.fadeInRemaining = juce::jmax (0, voice.fadeInRemaining - count);
    if (voice.fadeRemaining >= 0)
        voice.fadeRemaining -= count;
    if (voice.position >= audio.getNumSamples() || voice.fadeRemaining == 0)
        voice = Voice {};
}
}
