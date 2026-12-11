// Renders one kick (defaults, or name=value overrides) to a 32-bit float mono WAV, for comparing against reference samples.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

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
        std::fprintf (stderr, "usage: KickerRender <out.wav> [name=value ...]\n"
                              "names: sr tune shape decay sweep sweeptime click clicktone clicklength drive drivemode(0-2) tone level\n");
        return 1;
    }

    uint32_t sampleRate = 44100;
    kicker::KickParams params;

    for (int i = 2; i < argc; ++i)
    {
        const char* eq = std::strchr (argv[i], '=');
        if (eq == nullptr)
            continue;

        const std::string name (argv[i], static_cast<size_t> (eq - argv[i]));
        const float value = std::strtof (eq + 1, nullptr);

        if (name == "sr") sampleRate = static_cast<uint32_t> (value);
        else if (name == "tune") params.tuneHz = value;
        else if (name == "shape") params.shape = value;
        else if (name == "decay") params.decayMs = value;
        else if (name == "sweep") params.sweepSemitones = value;
        else if (name == "sweeptime") params.sweepTimeMs = value;
        else if (name == "click") params.clickLevel = value;
        else if (name == "clicktone") params.clickToneHz = value;
        else if (name == "clicklength") params.clickLengthMs = value;
        else if (name == "drive") params.drive = value;
        else if (name == "tone") params.toneHz = value;
        else if (name == "level") params.levelDb = value;
        else if (name == "drivemode") params.driveMode = static_cast<kicker::DriveMode> (static_cast<int> (value));
        else std::fprintf (stderr, "unknown parameter: %s\n", name.c_str());
    }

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
