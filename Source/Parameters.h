#pragma once

namespace kicker
{
enum class DriveMode
{
    soft,
    hard,
    fold
};

// Sound parameters for one kick. Defaults were tuned by rendering and measuring against the
// reference kicks (see docs/reference-kicks.md, "Rendered default vs. reference").
// Host-exposed parameters (step 3) fill one of these per block.
struct KickParams
{
    float tuneHz = 55.0f;          // settled pitch of the body
    float shape = 0.0f;            // 0 = sine, 1 = triangle
    float holdMs = 0.0f;           // amp stays at full level this long before the decay starts
    float decayMs = 280.0f;        // amp envelope falls 60 dB over this time, starting after Hold
    float tailLevel = 0.0f;        // 0..1 of peak: where the decay hands over to the tail; 0 = no tail
    float tailDecayMs = 600.0f;    // the tail falls 60 dB over this time (never faster than Decay)
    float sweepSemitones = 36.0f;  // starting pitch offset above Tune
    float sweepTimeMs = 25.0f;     // time constant of the pitch envelope (settles within 10% in ~3x this)
    float clickLevel = 0.5f;       // 0..1
    float clickToneHz = 5000.0f;   // high-pass cutoff of the noise click
    float clickLengthMs = 8.0f;    // click decays ~35 dB over this time
    float drive = 0.3f;            // 0..1
    DriveMode driveMode = DriveMode::soft;
    float toneHz = 20000.0f;       // output low-pass cutoff
    float levelDb = 0.0f;
    float velocitySensitivity = 0.7f; // 0 = velocity ignored, 1 = full range
};

// Tail levels below 0.01 % (-80 dB) are off: the knob reads "0 %" and the engine skips the tail.
// The limit sits a hair under 1e-4 so that 0.01 %, typed or after a round trip through the
// normalised range, stays on.
inline constexpr float minTailLevel = 0.999e-4f;
inline bool tailIsOn (const KickParams& p) { return p.tailLevel >= minTailLevel; }
}
