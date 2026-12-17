#include "SliceEngine.h"

namespace chopper
{
namespace
{
float hermite (float ym1, float y0, float y1, float y2, float t) noexcept
{
    const float c1 = 0.5f * (y1 - ym1);
    const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
    const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
    return ((c3 * t + c2) * t + c1) * t + y0;
}

float volumeGain (float db) noexcept
{
    return db <= minVolumeDb ? 0.0f : juce::Decibels::decibelsToGain (db);
}

int toSamples (float ms, double sampleRate) noexcept
{
    return juce::roundToInt (ms * 0.001 * sampleRate);
}
}

std::pair<float, float> SliceEngine::panGains (float pan) noexcept
{
    const float p = juce::jlimit (-1.0f, 1.0f, pan / 100.0f);
    return { p > 0.0f ? 1.0f - p : 1.0f, p < 0.0f ? 1.0f + p : 1.0f };
}

float SliceEngine::velocityGain (float velocity, float velSensPercent) noexcept
{
    const float sensitivity = juce::jlimit (0.0f, 1.0f, velSensPercent / 100.0f);
    return 1.0f - sensitivity + sensitivity * juce::jlimit (0.0f, 1.0f, velocity);
}

double SliceEngine::pitchRatio (const PadSettings& settings) noexcept
{
    return std::pow (2.0, (static_cast<double> (settings.pitch) + settings.fine / 100.0) / 12.0);
}

void SliceEngine::prepare (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    cutFadeLength = juce::jmax (1, juce::roundToInt (cutFadeSeconds * sampleRate));
    endFadeLength = juce::jmax (1, juce::roundToInt (endFadeSeconds * sampleRate));
    for (auto& voice : voices)
    {
        voice.active = false;
        voice.leftGain.reset (sampleRate, smoothingSeconds);
        voice.rightGain.reset (sampleRate, smoothingSeconds);
        voice.cutoff.reset (sampleRate, smoothingSeconds);
    }
}

float SliceEngine::clampCutoff (float hz) const noexcept
{
    return juce::jlimit (minCutoff, static_cast<float> (0.49 * sampleRate), hz);
}

void SliceEngine::cut (Voice& voice) noexcept
{
    if (voice.active && voice.cutRemaining < 0)
        voice.cutRemaining = cutFadeLength;
}

void SliceEngine::noteOn (int pad, float velocity, int firstSample, int endSample,
                          const std::array<PadSettings, numPads>& settings) noexcept
{
    if (! juce::isPositiveAndBelow (pad, numPads) || endSample <= firstSample)
        return;

    const int chokeGroup = settings[static_cast<size_t> (pad)].chokeGroup;
    for (auto& voice : voices)
    {
        if (! voice.active)
            continue;
        if (voice.pad == pad || (chokeGroup != 0 && settings[static_cast<size_t> (voice.pad)].chokeGroup == chokeGroup))
            cut (voice);
    }

    // A free voice, else the one closest to the end of its cut, else the oldest.
    Voice* chosen = nullptr;
    for (auto& voice : voices)
        if (! voice.active)
        {
            chosen = &voice;
            break;
        }
    if (chosen == nullptr)
        for (auto& voice : voices)
            if (voice.cutRemaining >= 0 && (chosen == nullptr || voice.cutRemaining < chosen->cutRemaining))
                chosen = &voice;
    if (chosen == nullptr)
        for (auto& voice : voices)
            if (chosen == nullptr || voice.startOrder < chosen->startOrder)
                chosen = &voice;

    auto& voice = *chosen;
    voice.active = true;
    voice.pad = pad;
    voice.startOrder = nextStartOrder++;
    voice.first = firstSample;
    voice.length = endSample - firstSample;
    voice.offset = 0.0;
    voice.played = 0;
    voice.velocityGain = velocityGain (velocity, settings[static_cast<size_t> (pad)].velSens);
    voice.released = false;
    voice.releaseRemaining = 0;
    voice.releaseLength = 0;
    voice.cutRemaining = -1;
    voice.filters = {};
    voice.lastCutoff = -1.0f;
    voice.lastResonance = -1.0f;
    updateTargets (voice, settings[static_cast<size_t> (pad)], true);
}

void SliceEngine::noteOff (int pad, const std::array<PadSettings, numPads>& settings) noexcept
{
    if (! juce::isPositiveAndBelow (pad, numPads) || ! settings[static_cast<size_t> (pad)].gate)
        return;
    for (auto& voice : voices)
        if (voice.active && voice.pad == pad && voice.cutRemaining < 0)
            voice.released = true;
}

void SliceEngine::stopAll() noexcept
{
    for (auto& voice : voices)
        voice.active = false;
}

int SliceEngine::getNumActiveVoices() const noexcept
{
    int count = 0;
    for (const auto& voice : voices)
        count += voice.active ? 1 : 0;
    return count;
}

bool SliceEngine::isPadPlaying (int pad) const noexcept
{
    for (const auto& voice : voices)
        if (voice.active && voice.pad == pad && voice.cutRemaining < 0)
            return true;
    return false;
}

void SliceEngine::updateTargets (Voice& voice, const PadSettings& settings, bool jump) noexcept
{
    const float volume = volumeGain (settings.volumeDb);
    const auto [left, right] = panGains (settings.pan);
    const float cutoff = clampCutoff (settings.cutoff);
    if (jump)
    {
        voice.leftGain.setCurrentAndTargetValue (volume * left);
        voice.rightGain.setCurrentAndTargetValue (volume * right);
        voice.cutoff.setCurrentAndTargetValue (cutoff);
    }
    else
    {
        voice.leftGain.setTargetValue (volume * left);
        voice.rightGain.setTargetValue (volume * right);
        voice.cutoff.setTargetValue (cutoff);
    }
}

void SliceEngine::render (const Sample& sample, juce::AudioBuffer<float>& buffer, int startSample, int numSamples,
                          const std::array<PadSettings, numPads>& settings) noexcept
{
    if (numSamples <= 0)
        return;
    for (auto& voice : voices)
        if (voice.active)
            renderVoice (voice, sample, buffer, startSample, numSamples, settings[static_cast<size_t> (voice.pad)]);
}

void SliceEngine::renderVoice (Voice& voice, const Sample& sample, juce::AudioBuffer<float>& buffer, int startSample,
                               int numSamples, const PadSettings& settings) noexcept
{
    const auto& source = sample.playback;
    const int sourceLength = source.getNumSamples();
    const int sourceChannels = juce::jmin (2, source.getNumChannels());
    if (sourceLength == 0 || sourceChannels == 0)
    {
        voice.active = false;
        return;
    }

    const double increment = pitchRatio (settings);
    const int fadeIn = toSamples (settings.fadeInMs, sampleRate);
    const int fadeOut = toSamples (settings.fadeOutMs, sampleRate);
    updateTargets (voice, settings, false);

    if (voice.released && voice.releaseLength == 0)
    {
        if (fadeOut == 0)
        {
            voice.active = false;
            return;
        }
        voice.releaseLength = fadeOut;
        voice.releaseRemaining = fadeOut;
    }

    // A fully open filter passes the audio untouched; it keeps running so that closing it again is smooth.
    const bool filterOpen = ! voice.cutoff.isSmoothing()
                            && (settings.highPass ? settings.cutoff <= minCutoff : settings.cutoff >= maxCutoff);
    const float resonance = juce::jlimit (0.0f, 100.0f, settings.resonance);

    const int outChannels = juce::jmin (2, buffer.getNumChannels());
    const float* in[2] = { source.getReadPointer (0), source.getReadPointer (sourceChannels - 1) };
    float* out[2] = { buffer.getWritePointer (0), buffer.getWritePointer (outChannels - 1) };
    const int lastSample = voice.first + voice.length - 1;

    for (int i = 0; i < numSamples; ++i)
    {
        if (voice.offset >= voice.length)
        {
            voice.active = false;
            return;
        }

        float envelope = 1.0f;
        if (fadeIn > 0 && voice.played < fadeIn)
            envelope = static_cast<float> (voice.played) / static_cast<float> (fadeIn);

        const double remaining = (voice.length - voice.offset) / increment; // output samples to the slice end
        if (! settings.gate)
        {
            if (fadeOut > 0 && remaining < fadeOut)
                envelope *= static_cast<float> (remaining / fadeOut);
        }
        else
        {
            if (remaining < endFadeLength)
                envelope *= static_cast<float> (remaining / endFadeLength);
            if (voice.released)
            {
                if (voice.releaseRemaining <= 0)
                {
                    voice.active = false;
                    return;
                }
                envelope *= static_cast<float> (voice.releaseRemaining) / static_cast<float> (voice.releaseLength);
                --voice.releaseRemaining;
            }
        }
        if (voice.cutRemaining >= 0)
        {
            if (voice.cutRemaining == 0)
            {
                voice.active = false;
                return;
            }
            envelope *= static_cast<float> (voice.cutRemaining) / static_cast<float> (cutFadeLength);
            --voice.cutRemaining;
        }

        const double position = settings.reverse ? lastSample - voice.offset : voice.first + voice.offset;
        const int index = static_cast<int> (std::floor (position));
        const auto t = static_cast<float> (position - index);
        const int im1 = juce::jlimit (0, sourceLength - 1, index - 1);
        const int i0 = juce::jlimit (0, sourceLength - 1, index);
        const int i1 = juce::jlimit (0, sourceLength - 1, index + 1);
        const int i2 = juce::jlimit (0, sourceLength - 1, index + 2);

        const float cutoff = voice.cutoff.getNextValue();
        if (! juce::exactlyEqual (cutoff, voice.lastCutoff) || ! juce::exactlyEqual (resonance, voice.lastResonance))
        {
            const float q = 0.7071f * std::pow (17.0f, resonance / 100.0f);
            const auto g = static_cast<float> (std::tan (juce::MathConstants<double>::pi * cutoff / sampleRate));
            voice.k = 1.0f / q;
            voice.a1 = 1.0f / (1.0f + g * (g + voice.k));
            voice.a2 = g * voice.a1;
            voice.a3 = g * voice.a2;
            voice.lastCutoff = cutoff;
            voice.lastResonance = resonance;
        }

        const float gains[2] = { voice.leftGain.getNextValue() * voice.velocityGain * envelope,
                                 voice.rightGain.getNextValue() * voice.velocityGain * envelope };

        for (int channel = 0; channel < 2; ++channel)
        {
            const float* src = in[channel];
            const float x = juce::exactlyEqual (t, 0.0f) ? src[i0] : hermite (src[im1], src[i0], src[i1], src[i2], t);

            auto& f = voice.filters[static_cast<size_t> (channel)];
            const float v3 = x - f.ic2;
            const float v1 = voice.a1 * f.ic1 + voice.a2 * v3;
            const float v2 = f.ic2 + voice.a2 * f.ic1 + voice.a3 * v3;
            f.ic1 = 2.0f * v1 - f.ic1;
            f.ic2 = 2.0f * v2 - f.ic2;
            const float filtered = settings.highPass ? x - voice.k * v1 - v2 : v2;

            const float y = (filterOpen ? x : filtered) * gains[channel];
            if (outChannels == 1)
                out[0][startSample + i] += 0.5f * y;
            else
                out[channel][startSample + i] += y;
        }

        voice.offset += increment;
        ++voice.played;
    }
}
}
