# Changelog

All notable changes to Kicker are documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Shared `suite_ui` JUCE module (`modules/suite_ui`) with the theme, the embedded Inter and JetBrains Mono fonts, the look and feel and the controls, so future instruments and effects can share the same look (MTU-81).
- Two-stage decay with a sub tail (Tail, Tail Decay). When the decay falls to the Tail level, the kick carries on at the slower Tail Decay rate with no step in level. Tail defaults to off, so existing sessions, presets and the factory presets sound exactly as before. The waveform stretches to show the whole tail, up to 3.5 s (MTU-80).
- Hold stage in the amp envelope: the kick stays at full level for 0–200 ms before Decay starts. The Hold knob sits next to Decay in the new Amp Envelope panel. The pitch sweep is unaffected, and Hold defaults to 0, so existing sessions, presets and the factory presets sound exactly as before (MTU-79).

### Changed
- Kicker now lives in `plugins/Kicker` of the Neon Spectrum monorepo and builds with the suite's shared CMake setup. The plug-in itself, its identity (`aumu Kckr Mtrn`) and its preset folder are unchanged. Release tags are now `kicker/vX.Y.Z`.
- New Signal flow UI: the controls sit in six cards in signal order (Pitch > Body > Amp Env + Click > Drive > Output), each in its own colour, with the drive mode as Soft/Hard/Fold buttons. The waveform shows the amp envelope, click window and pitch sweep in the same colours, the header has a new preset bar with a FACTORY/USER badge, and a Play bar has a MIDI-in light. The window is now 910 × 646. The sound is unchanged (MTU-81).

## [0.10.0] - 2026-12-15

### Added
- Audio Unit (AU) build. It's an instrument (`aumu Kckr Mtrn`) installed to `~/Library/Audio/Plug-Ins/Components`, and CI validates it with `auval` and pluginval (MTU-75, #12).
- Spectrum display next to the waveform. It shows the rendered kick on a 20 Hz–20 kHz log axis, with the settled fundamental marked and shown as Hz and note name (MTU-76, #13).
- User presets: Save As, Rename and Delete from the preset menu. Presets are stored one file each in `~/Library/Audio/Presets/mturnbo/Kicker`. The preset name shows a `*` when the sound differs from the saved preset (MTU-77, #14).

### Changed
- Release builds use ThinLTO with a link cache instead of full LTO. The sound is bit-identical, and rebuilds are much faster (MTU-78, #15).
- CI caches compiler output (ccache), link output and the JUCE/Catch2 downloads. A warm run takes about 1.5 minutes instead of about 3 (MTU-78, #15).

## [0.9.0] - 2026-12-12

All of v1's features are built. 1.0.0 will follow once the sound has been tuned in Ableton (MTU-71).

### Added
- JUCE 8 CMake project producing a VST3 and a standalone app, with Catch2 tests and pluginval checks. Includes an analysis of the 50 reference kicks in `docs/reference-kicks.md` (#1).
- Kick sound engine:
  - sine-to-triangle body with an exponential pitch sweep and an exponential amp decay
  - seeded noise click
  - soft, hard and fold drive
  - tone filter, level and velocity sensitivity
  - sample-accurate MIDI handling and a click-free retrigger
  - `KickerRender` CLI (#2)
- 13 automatable host parameters with readable value text. Settings are saved and restored with the host session. Output parameters are smoothed (MTU-68, #3).
- Seven factory presets: Init, 808 Long, 909 Punch, Techno Rumble, Hard Clip, Short Tight and Sub Boom. They're exposed as host programs and saved with the session (MTU-69, #4).
- Plug-in UI (MTU-70, #5):
  - preset selector
  - waveform and pitch-sweep display
  - knob panels with typed value fields
  - Play pad for auditioning
  - keyboard focus only while typing, program-change notification, edit gestures for typed values, and a throttled waveform refresh
- UI snapshot in the README (#6).
- Semantic versioning. The `VERSION` file is the single source of truth, the version is shown in the plug-in header, and the build records the git commit (MTU-72, #7).

### Changed
- The KICKER title in the header now uses Racing Sans One. The font is embedded in the plug-in and licensed under the SIL OFL 1.1, which is in `Resources/Fonts/OFL.txt`. The header tagline is capitalised as "Kick Drum Synth" (MTU-73, #8).

[Unreleased]: https://github.com/mturnbo/Kicker/compare/v0.10.0...HEAD
[0.10.0]: https://github.com/mturnbo/Kicker/compare/v0.9.0...v0.10.0
[0.9.0]: https://github.com/mturnbo/Kicker/releases/tag/v0.9.0
