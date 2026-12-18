#include "dsp/Glide.h"

#include <cmath>

namespace rumbler
{
void Glide::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    jumpTo (target);
}

void Glide::jumpTo (double note)
{
    current = note;
    target = note;
    step = 0.0;
    remaining = 0;
}

void Glide::glideTo (double note, float glideMs)
{
    const int samples = static_cast<int> (std::lround (static_cast<double> (glideMs) * 0.001 * sampleRate));
    if (samples <= 0)
    {
        jumpTo (note);
        return;
    }

    target = note;
    remaining = samples;
    step = (target - current) / samples;
}

double Glide::next()
{
    if (remaining > 0)
    {
        current = --remaining == 0 ? target : current + step;
    }
    return current;
}
}
