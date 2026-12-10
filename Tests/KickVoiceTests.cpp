#include <catch2/catch_test_macros.hpp>

#include "dsp/KickVoice.h"

TEST_CASE ("KickVoice starts inactive and becomes active when triggered")
{
    kicker::KickVoice voice;
    voice.prepare (48000.0);

    REQUIRE_FALSE (voice.isActive());
    REQUIRE (voice.getSampleRate() == 48000.0);

    voice.trigger (1.0f);
    REQUIRE (voice.isActive());
}

TEST_CASE ("KickVoice stub renders silence")
{
    kicker::KickVoice voice;
    voice.prepare (44100.0);
    voice.trigger (1.0f);

    for (int i = 0; i < 512; ++i)
        REQUIRE (voice.renderSample() == 0.0f);
}
