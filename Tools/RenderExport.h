#pragma once

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "RenderArgs.h"
#include "dsp/KickVoice.h"

namespace kicker::render
{
inline constexpr double minSeconds = 1.0;
inline constexpr double maxSeconds = 10.0; // well past the longest possible kick (about 5.2 s)

// Renders one full-velocity kick for 1 second, as before. With Tail on, it carries on until the voice
// falls silent (its -100 dB cut-off), so a long tail is never cut off.
inline std::vector<float> renderForExport (const Settings& settings)
{
    KickVoice voice;
    voice.prepare (settings.sampleRate);
    voice.setParams (settings.params);
    voice.trigger (127);

    const auto minSamples = static_cast<size_t> (minSeconds * settings.sampleRate);
    const auto maxSamples = static_cast<size_t> (maxSeconds * settings.sampleRate);
    constexpr size_t blockSize = 512;

    std::vector<float> samples (minSamples);
    voice.render (samples.data(), static_cast<int> (samples.size()));
    while (settings.params.tailLevel > 0.0f && voice.isActive() && samples.size() < maxSamples)
    {
        const auto start = samples.size();
        samples.resize (std::min (start + blockSize, maxSamples));
        voice.render (samples.data() + start, static_cast<int> (samples.size() - start));
    }
    return samples;
}

// Writes 32-bit float mono WAV. Returns false if the file couldn't be written.
inline bool writeWav (const std::string& path, const std::vector<float>& samples, uint32_t sampleRate)
{
    std::ofstream f (path, std::ios::binary);
    const auto writeU32 = [&f] (uint32_t v) { f.write (reinterpret_cast<const char*> (&v), 4); };
    const auto writeU16 = [&f] (uint16_t v) { f.write (reinterpret_cast<const char*> (&v), 2); };

    const auto dataBytes = static_cast<uint32_t> (samples.size() * sizeof (float));
    f.write ("RIFF", 4);
    writeU32 (36 + dataBytes);
    f.write ("WAVEfmt ", 8);
    writeU32 (16);
    writeU16 (3); // IEEE float
    writeU16 (1);
    writeU32 (sampleRate);
    writeU32 (sampleRate * 4);
    writeU16 (4);
    writeU16 (32);
    f.write ("data", 4);
    writeU32 (dataBytes);
    f.write (reinterpret_cast<const char*> (samples.data()), static_cast<std::streamsize> (dataBytes));
    return static_cast<bool> (f);
}
}
