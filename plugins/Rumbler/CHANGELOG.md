# Changelog

All notable changes to Rumbler are documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- New plug-in: Rumbler, a mono bass synth instrument (VST3, AU and standalone; `aumu Rmbl Mtrn`) with three layers that play together (MTU-88).
- Squelch layer: one band-limited saw or square oscillator (Tune ±12 st) into a 24 dB/oct resonant ladder lowpass (Cutoff 20 Hz to 12 kHz, Resonance up to just below self-oscillation), a decaying filter envelope (Decay 30 ms to 2.5 s) with Env Mod, Accent (more level, cutoff and resonance on accented notes) and a gate-style amp envelope (Amp Decay 30 ms to 3 s) (MTU-88).
- Body layer: two oscillators (saw, square, pulse, triangle), Osc 2 tune ±24 st and ±50 ct, Osc Mix, Pulse Width 5 to 95 %, a multimode filter (LP 12, LP 24, BP, HP; Cutoff 20 Hz to 18 kHz, Resonance), a filter ADSR with ±100 % amount, and an amp ADSR (MTU-88).
- Sub layer: sine or triangle at the played note or an octave down, its own ADSR, soft-saturation Drive (clean at 0 %) and a Low Cut (Off, 20 Hz, 30 Hz). No filter, mono (MTU-88).
- Mixer: Level (−inf to +6 dB) and Mute for each layer, and an Output level. Squelch and Body are summed first, then the Sub joins (MTU-88).
- Mono voice: the last note played wins, and releasing it falls back to a note still held. Velocity at or above Accent Threshold (default 100) accents the note; Velocity sets level below that. A note that starts before the previous one is released slides to its pitch without retriggering the envelopes, over Glide (0 to 500 ms). Glide Mode Legato glides only on slides, Always on every note. Pitch bend range ±2 st by default, up to ±12 st. All Sound Off (CC 120) silences at once; All Notes Off (CC 123) lets the releases ring (MTU-88).
- A plain card layout of every control, 910 × 806, until the full screen arrives (MTU-88).
