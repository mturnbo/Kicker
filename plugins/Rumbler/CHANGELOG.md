# Changelog

All notable changes to Rumbler are documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.1.0] - 2026-12-18

First release.

### Added
- New plug-in: Rumbler, a mono bass synth instrument (VST3, AU and standalone; `aumu Rmbl Mtrn`) with three layers that play together (MTU-88).
- Squelch layer: one band-limited saw or square oscillator (Tune ±12 st) into a 24 dB/oct resonant ladder lowpass (Cutoff 20 Hz to 12 kHz, Resonance up to just below self-oscillation), a decaying filter envelope (Decay 30 ms to 2.5 s) with Env Mod, Accent (more level, cutoff and resonance on accented notes) and a gate-style amp envelope (Amp Decay 30 ms to 3 s) (MTU-88).
- Body layer: two oscillators (saw, square, pulse, triangle), Osc 2 tune ±24 st and ±50 ct, Osc Mix, Pulse Width 5 to 95 %, a multimode filter (LP 12, LP 24, BP, HP; Cutoff 20 Hz to 18 kHz, Resonance), a filter ADSR with ±100 % amount, and an amp ADSR (MTU-88).
- Sub layer: sine or triangle at the played note or an octave down, its own ADSR, soft-saturation Drive (clean at 0 %) and a Low Cut (Off, 20 Hz, 30 Hz). No filter, mono (MTU-88).
- Mixer: Level (−inf to +6 dB) and Mute for each layer, and an Output level. Squelch and Body are summed first, then the Sub joins (MTU-88).
- Mono voice: the last note played wins, and releasing it falls back to a note still held. Velocity at or above Accent Threshold (default 100) accents the note; Velocity sets level below that. A note that starts before the previous one is released slides to its pitch without retriggering the envelopes, over Glide (0 to 500 ms). Glide Mode Legato glides only on slides, Always on every note. Pitch bend range ±2 st by default, up to ±12 st. All Sound Off (CC 120) silences at once; All Notes Off (CC 123) lets the releases ring (MTU-88).
- Drive: one saturation stage on the Squelch + Body mix with Amount (clean at 0 %), Tone (a lowpass on the driven sound, 500 Hz to 18 kHz) and Mix (dry at 0 %). Sub Thru sends the Sub through the drive too; it is off by default, so the low end stays clean (MTU-89).
- LFO: sine, triangle, saw, square or sample-and-hold, at a free rate (0.05 to 20 Hz) or synced to the host tempo (1/32 to 4 bars), with optional restart on each new note (not on slides). Depth sends it to one target at a time: Body cutoff, Squelch cutoff, pitch (up to ±12 st) or Body pulse width (MTU-89).
- Mod wheel (CC 1): Off, Cutoff (opens both filters up to 3 octaves) or LFO Depth (raises the depth towards 100 %, the default) (MTU-89).
- User presets, as in Kicker and Chopper: the preset pill steps through them, and its menu has Save, Save As, Rename, Delete, Init and Reveal in Finder. Each preset is a `.rumblerpreset` file in `~/Library/Audio/Presets/mturnbo/Rumbler`. A Set remembers its preset's name and shows `*` when the sound has changed. No factory presets (MTU-89).
- The main screen, 910 × 806: the output scope (with each layer's trace) and spectrum, the Squelch, Body and Sub lanes with Level and Mute in each title row, a live box showing the note playing with Accent and Slide lights, and the Drive and Output cards. The ••• buttons open the LFO settings with Osc 2 Fine (on the Body lane) and the voice settings (on the Output card) (MTU-89).
