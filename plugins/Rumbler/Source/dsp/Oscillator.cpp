#include "dsp/Oscillator.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace rumbler
{
float polyBlep (double t, double dt)
{
    if (t < dt)
    {
        const double x = t / dt;
        return static_cast<float> (x + x - x * x - 1.0);
    }
    if (t > 1.0 - dt)
    {
        const double x = (t - 1.0) / dt;
        return static_cast<float> (x * x + x + x + 1.0);
    }
    return 0.0f;
}

double noteToHz (double note)
{
    return 440.0 * std::exp2 ((note - 69.0) / 12.0);
}

void Oscillator::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
}

void Oscillator::reset (double startPhase)
{
    phase = startPhase - std::floor (startPhase);
}

void Oscillator::setFrequency (double hz)
{
    // Kept below Nyquist so the PolyBLEP correction stays inside one sample on either side of a step.
    increment = std::clamp (hz / sampleRate, 0.0, 0.45);
}

void Oscillator::advance()
{
    phase += increment;
    if (phase >= 1.0)
        phase -= 1.0;
}

float Oscillator::next (Waveform waveform, float pulseWidth)
{
    const double t = phase;
    const double dt = increment;
    float value = 0.0f;

    switch (waveform)
    {
        case Waveform::saw:
            value = static_cast<float> (2.0 * t - 1.0) - polyBlep (t, dt);
            break;

        case Waveform::square:
        case Waveform::pulse:
        {
            const double width = waveform == Waveform::square ? 0.5 : std::clamp (static_cast<double> (pulseWidth), 0.05, 0.95);
            double fall = t - width;
            if (fall < 0.0)
                fall += 1.0;
            value = (t < width ? 1.0f : -1.0f) + polyBlep (t, dt) - polyBlep (fall, dt);
            // Remove the DC a narrow pulse carries, so changing the width doesn't shift the level.
            value -= static_cast<float> (2.0 * width - 1.0);
            break;
        }

        case Waveform::triangle:
            value = static_cast<float> (1.0 - 4.0 * std::abs (t - 0.5));
            break;
    }

    advance();
    return value;
}

float Oscillator::nextSine()
{
    const auto value = static_cast<float> (std::sin (2.0 * std::numbers::pi * phase));
    advance();
    return value;
}

float Oscillator::nextTriangle()
{
    const auto value = static_cast<float> (1.0 - 4.0 * std::abs (phase - 0.5));
    advance();
    return value;
}
}
