#pragma once

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "Parameters.h"

namespace kicker::render
{
inline constexpr auto usage = "usage: KickerRender <out.wav> [name=value ...]\n"
                              "names: sr tune shape hold decay tail(0-1) taildecay sweep sweeptime click clicktone clicklength drive "
                              "drivemode(0-2) tone level\n";

struct Settings
{
    uint32_t sampleRate = 44100;
    KickParams params;
};

// Applies one name=value argument. Returns false, changing nothing, if the argument is malformed,
// the value isn't a number, or the name is unknown.
inline bool applyArgument (const std::string& argument, Settings& settings)
{
    const auto eq = argument.find ('=');
    if (eq == std::string::npos || eq == 0 || eq + 1 == argument.size())
        return false;

    const std::string name = argument.substr (0, eq);
    const std::string text = argument.substr (eq + 1);
    char* end = nullptr;
    errno = 0;
    const float value = std::strtof (text.c_str(), &end);
    if (errno != 0 || end != text.c_str() + text.size())
        return false;

    KickParams& p = settings.params;
    if (name == "sr") settings.sampleRate = static_cast<uint32_t> (value);
    else if (name == "tune") p.tuneHz = value;
    else if (name == "shape") p.shape = value;
    else if (name == "hold") p.holdMs = value;
    else if (name == "decay") p.decayMs = value;
    else if (name == "tail") p.tailLevel = value;
    else if (name == "taildecay") p.tailDecayMs = value;
    else if (name == "sweep") p.sweepSemitones = value;
    else if (name == "sweeptime") p.sweepTimeMs = value;
    else if (name == "click") p.clickLevel = value;
    else if (name == "clicktone") p.clickToneHz = value;
    else if (name == "clicklength") p.clickLengthMs = value;
    else if (name == "drive") p.drive = value;
    else if (name == "tone") p.toneHz = value;
    else if (name == "level") p.levelDb = value;
    else if (name == "drivemode") p.driveMode = static_cast<DriveMode> (static_cast<int> (value));
    else return false;

    return true;
}
}
