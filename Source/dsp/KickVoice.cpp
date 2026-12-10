#include "dsp/KickVoice.h"

namespace kicker
{
void KickVoice::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    active = false;
}

void KickVoice::trigger (float)
{
    active = true;
}

float KickVoice::renderSample()
{
    return 0.0f;
}
}
