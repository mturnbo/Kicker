// Renders one kick (defaults, or name=value overrides) to a 32-bit float mono WAV, for comparing against reference samples.
#include <cstdio>

#include "RenderExport.h"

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

    const auto samples = kicker::render::renderForExport (settings);
    return kicker::render::writeWav (argv[1], samples, settings.sampleRate) ? 0 : 1;
}
