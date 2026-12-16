#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "RenderArgs.h"

using kicker::render::applyArgument;

TEST_CASE ("KickerRender sets Hold and every other documented name")
{
    kicker::render::Settings s;
    CHECK (applyArgument ("hold=100", s));
    CHECK_THAT (s.params.holdMs, Catch::Matchers::WithinAbs (100.0, 0.0));

    CHECK (applyArgument ("sr=48000", s));
    CHECK (s.sampleRate == 48000);
    for (const char* argument : { "tune=50", "shape=0.5", "decay=300", "tail=0.1", "taildecay=1500", "sweep=24", "sweeptime=30", "click=0.2",
                                  "clicktone=4000", "clicklength=5", "drive=0.4", "drivemode=2", "tone=8000", "level=-3" })
    {
        CAPTURE (argument);
        CHECK (applyArgument (argument, s));
    }
    CHECK (s.params.driveMode == kicker::DriveMode::fold);
    CHECK_THAT (s.params.tailLevel, Catch::Matchers::WithinAbs (0.1, 1.0e-7));
    CHECK_THAT (s.params.tailDecayMs, Catch::Matchers::WithinAbs (1500.0, 0.0));
    CHECK_THAT (s.params.levelDb, Catch::Matchers::WithinAbs (-3.0, 0.0));
}

TEST_CASE ("KickerRender rejects unknown names and bad values without changing anything")
{
    kicker::render::Settings s;
    for (const char* argument : { "hodl=100", "hold", "hold=", "=100", "hold=abc", "hold=10ms", "" })
    {
        CAPTURE (argument);
        CHECK_FALSE (applyArgument (argument, s));
    }
    CHECK_THAT (s.params.holdMs, Catch::Matchers::WithinAbs (kicker::KickParams {}.holdMs, 0.0));
    CHECK (s.sampleRate == 44100);
}

TEST_CASE ("The usage text lists Hold")
{
    CHECK (std::string (kicker::render::usage).find (" hold ") != std::string::npos);
    CHECK (std::string (kicker::render::usage).find (" taildecay ") != std::string::npos);
}
