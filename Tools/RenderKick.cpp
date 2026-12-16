// Renders one kick (defaults, or name=value overrides) to a 32-bit float mono WAV, for comparing against reference samples.
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <vector>

#include "RenderArgs.h"
#include "dsp/KickVoice.h"

namespace
{
void writeU32 (std::ofstream& f, uint32_t v) { f.write (reinterpret_cast<const char*> (&v), 4); }
void writeU16 (std::ofstream& f, uint16_t v) { f.write (reinterpret_cast<const char*> (&v), 2); }
}

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::fputs (kicker::render::usage, stderr);
        return 1;
    }

    kicker::render::Settings settings;
    for (int i = 2; i < argc; ++i)
    {
        // Stop before writing anything, so a typo can't produce a default kick that looks like a result.
        if (! kicker::render::applyArgument (argv[i], settings))
        {
            std::fprintf (stderr, "unknown or malformed parameter: %s\n", argv[i]);
            std::fputs (kicker::render::usage, stderr);
            return 2;
        }
    }

    const uint32_t sampleRate = settings.sampleRate;
    const kicker::KickParams& params = settings.params;

    kicker::KickVoice voice;
    voice.prepare (sampleRate);
    voice.setParams (params);
    voice.trigger (127);

    std::vector<float> samples (sampleRate); // 1 second
    voice.render (samples.data(), static_cast<int> (samples.size()));

    const uint32_t dataBytes = static_cast<uint32_t> (samples.size() * sizeof (float));
    std::ofstream f (argv[1], std::ios::binary);
    f.write ("RIFF", 4);
    writeU32 (f, 36 + dataBytes);
    f.write ("WAVEfmt ", 8);
    writeU32 (f, 16);
    writeU16 (f, 3); // IEEE float
    writeU16 (f, 1);
    writeU32 (f, sampleRate);
    writeU32 (f, sampleRate * 4);
    writeU16 (f, 4);
    writeU16 (f, 32);
    f.write ("data", 4);
    writeU32 (f, dataBytes);
    f.write (reinterpret_cast<const char*> (samples.data()), dataBytes);

    return f ? 0 : 1;
}
