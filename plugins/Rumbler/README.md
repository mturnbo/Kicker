# Rumbler

Rumbler is a mono bass synthesizer instrument (VST3 and Audio Unit) for macOS, built with JUCE, in the [Neon Spectrum](../../README.md) suite. Three layers play together from MIDI:

- **Squelch**: one saw or square oscillator into a resonant 24 dB ladder lowpass, with a decaying filter envelope, Env Mod and Accent.
- **Body**: two oscillators (saw, square, pulse, triangle) into a multimode filter (LP 12, LP 24, BP, HP) with filter and amp ADSRs.
- **Sub**: a clean sine or triangle, at the note or an octave down, with its own ADSR, a little drive and a low cut. It joins after the drive stage so the low end stays clean, unless Sub Thru is on.

Squelch and Body go through one **Drive** stage (Amount, Tone, Mix). One **LFO** (sine, triangle, saw, square or sample-and-hold, free or synced to the tempo) moves the Body cutoff, the Squelch cutoff, the pitch or the pulse width. The mod wheel opens the filters or raises the LFO depth.

The voice is mono: the last note wins, and releasing it falls back to a note still held. Velocity at or above Accent At (100 by default) accents the note. A note that starts before the previous one ends slides to its pitch without retriggering the envelopes, over the Glide time.

On screen, the ••• button on the Body lane opens the LFO's wave, target, sync and restart settings (and Osc 2 Fine); the one on the Output card opens the voice settings: glide mode, Accent At, velocity, bend range and the mod wheel.

User presets are files in `~/Library/Audio/Presets/mturnbo/Rumbler`; save, rename and delete them from the preset pill's menu. Rumbler has no factory presets.

Version 0.1.0 is in progress; see [CHANGELOG.md](CHANGELOG.md).

## Build

Rumbler builds with the rest of the suite; see [Building](../../README.md#building) in the suite README. From the repository root:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Rumbler_VST3 Rumbler_AU -j
build/plugins/Rumbler/Tests/RumblerTests
```

The DSP lives in `Source/dsp` as plain classes (oscillator, filters, envelopes, note tracker, glide, layers, drive, LFO and `RumblerEngine`), tested on their own in `Tests/`.
