# Rumbler

Rumbler is a mono bass synthesizer instrument (VST3 and Audio Unit) for macOS, built with JUCE, in the [Neon Spectrum](../../README.md) suite. Three layers play together from MIDI:

- **Squelch**: one saw or square oscillator into a resonant 24 dB ladder lowpass, with a decaying filter envelope, Env Mod and Accent.
- **Body**: two oscillators (saw, square, pulse, triangle) into a multimode filter (LP 12, LP 24, BP, HP) with filter and amp ADSRs.
- **Sub**: a clean sine or triangle, at the note or an octave down, with its own ADSR, a little drive and a low cut. It joins after the drive stage so the low end stays clean.

The voice is mono: the last note wins, and releasing it falls back to a note still held. Velocity at or above Accent At (100 by default) accents the note. A note that starts before the previous one ends slides to its pitch without retriggering the envelopes, over the Glide time.

Version 0.1.0 is in progress; see [CHANGELOG.md](CHANGELOG.md). Drive, the LFO, the full screen and user presets come next.

## Build

Rumbler builds with the rest of the suite; see [Building](../../README.md#building) in the suite README. From the repository root:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Rumbler_VST3 Rumbler_AU -j
build/plugins/Rumbler/Tests/RumblerTests
```

The DSP lives in `Source/dsp` as plain classes (oscillator, filters, envelopes, note tracker, glide, layers and `RumblerEngine`), tested on their own in `Tests/`.
