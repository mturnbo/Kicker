# Chopper

Chopper is a sample chopper instrument (VST3 and Audio Unit) for macOS, built with JUCE. It is part of the [Neon Spectrum](../../README.md) suite. You load one sample, cut it into segments and play each segment from a MIDI pad.

![Chopper plugin window](docs/ui-snapshot.png)

_The Chopper window: a drum loop chopped on its beats, with pad 6's slice selected._

Current version: **0.1.0**. See [CHANGELOG.md](CHANGELOG.md).

## Using Chopper

- **Load a sample:** use Load sample… or drop a file on the window. Chopper takes WAV, AIFF, MP3, FLAC and Apple Lossless (.m4a or .caf), mono or stereo, up to 10 s. The header shows the file's length, rate, channels and how many beats Chopper found in it.
- **Chop it:** there are 16 pads on MIDI notes C1 to D#2, in Drum Rack order with pad 1 at the bottom left. A new sample gives pad 1 a slice up to the first beat. Clicking an empty pad gives it a slice from where the pad below it ends to the next beat (or 0.5 s if no beat follows). Clicking pads 1 to 8 in order chops a loop on its beats.
- **Fine-tune:** the selected pad's slice has a handle at each edge. Drag an edge to move it, or drag the middle to move the whole slice. Edges snap to beats while **Snap to beats** is on; hold ⌘ to place them freely.
  - To zoom, pinch, use ⌘-scroll or the − / + / Fit buttons over the waveform, or double-click the slice to frame it.
  - To scroll, swipe sideways, use Shift-scroll or drag in the overview strip under the timeline.
  - Right-click a pad to clear its slice.
- **Shape each pad:** click a pad to hear it and show its settings. The settings are pitch and fine tune, direction, one-shot or gate, choke group, velocity sensitivity, volume, pan, fade in and out, and a low- or high-pass filter, all automatable.
- **Preview:** the Rewind and Play/Pause buttons next to Load sample… play the whole sample.
- **Presets:** click the preset name for the menu, which has your presets, Save, Save As…, Rename…, Delete…, Init and Reveal Presets in Finder. The arrows step through your presets. A preset holds everything: the sample's audio, the slices, the pads' settings and Snap to beats. Presets are saved one file each (`<Name>.chopperpreset`) in `~/Library/Audio/Presets/mturnbo/Chopper`, so back up that folder to keep them. Chopper has no factory presets. See [docs/presets.md](docs/presets.md).
- **Saved Sets:** the sample, the slices, the pads' settings and the preset name are saved inside the plug-in's state. A Live Set reopens with them even if the original file has moved.

## Build

Chopper builds with the rest of the suite; see [Building](../../README.md#building) in the suite README. From the repository root:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Chopper_VST3 Chopper_AU -j
ctest --test-dir build -C Release
```

The build copies `Chopper.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `Chopper.component` to `~/Library/Audio/Plug-Ins/Components/`. To check the AU, run `auval -v aumu Chop Mtrn`. A standalone app is at `build/plugins/Chopper/Chopper_artefacts/Release/Standalone/Chopper.app`.

To regenerate the UI snapshots at 2x scale, run `build/plugins/Chopper/Tests/ChopperTests "[snapshot]"`. It writes `/tmp/chopper_ui*.png`; copy `/tmp/chopper_ui_chopped.png` to `docs/ui-snapshot.png`.

## Versioning and releases

Chopper uses [Semantic Versioning](https://semver.org). The version lives in the `VERSION` file, and the build reads it from there for the plug-in bundle and the version shown in the header.

To release:
1. Update `VERSION`.
2. Move the `[Unreleased]` notes in `CHANGELOG.md` under a new version heading.
3. Update the version in this README and in the suite README's plug-in table.
4. After the change is merged and CI is green on main, tag the merge commit with an annotated tag: `git tag -a chopper/vX.Y.Z -m "Chopper X.Y.Z"`, then `git push origin chopper/vX.Y.Z`.

Version numbers mean:
- MAJOR: changes that break saved Sets or presets (for example, renamed parameter IDs or a state format older Chopper can't read)
- MINOR: new features
- PATCH: fixes

## License

Chopper's own source code is released under the [MIT License](../../LICENSE).

Built plug-ins also contain the JUCE framework. JUCE is fetched at build time and isn't part of this repository. It's dual-licensed under the [AGPLv3](https://www.gnu.org/licenses/agpl-3.0.en.html) or the commercial [JUCE 8 licence](https://juce.com/legal/juce-8-licence/), so a distributed binary has to satisfy one of those two.

The bundled fonts are under the SIL Open Font License 1.1: Racing Sans One ([licence](Resources/Fonts/OFL.txt)), Inter ([licence](../../modules/suite_ui/fonts/Inter-OFL.txt)) and JetBrains Mono ([licence](../../modules/suite_ui/fonts/JetBrainsMono-OFL.txt)).
