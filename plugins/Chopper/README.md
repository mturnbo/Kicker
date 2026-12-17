# Chopper

Chopper is a sample chopper instrument (VST3 and Audio Unit) for macOS, built with JUCE. It is part of the [Neon Spectrum](../../README.md) suite. You load one sample, cut it into segments and play each segment from a MIDI pad.

Current version: **0.1.0** (in development). See [CHANGELOG.md](CHANGELOG.md).

What works so far: loading a sample (Load sample… or drag and drop; WAV, AIFF, MP3, FLAC or Apple Lossless (.m4a or .caf), mono or stereo, up to 10 s) and showing it with its waveform and a timeline. 16 pads on MIDI notes C1 to D#2, in Drum Rack order with pad 1 at the bottom left, each play a slice of the sample. Chopper finds the beats in the sample, and clicking an empty pad gives it a slice from where the pad below it ends to the next beat, so clicking pads 1 to 8 chops a loop on its beats. Drag the selected slice's handles or middle on the waveform to change it; edges snap to beats while Snap to beats is on (hold Command to place them freely). Right-click a pad to clear its slice. To fine-tune, zoom the waveform with a pinch, Command-scroll or the − / + / Fit buttons, scroll it with a sideways swipe, Shift-scroll or the overview strip, and double-click the selected slice to frame it. Click a pad to hear it and show its settings: pitch and fine tune, direction, one-shot or gate, choke group, velocity sensitivity, volume, pan, fades and a low- or high-pass filter, all automatable. The Rewind and Play/Pause buttons next to Load sample… preview the whole sample. The sample, the pads' settings and their slices are saved inside the plug-in's state, so a saved Live Set keeps them even if the file moves. Chopper has no factory presets.

## Build

Chopper builds with the rest of the suite; see [Building](../../README.md#building) in the suite README. From the repository root:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Chopper_VST3 Chopper_AU -j
ctest --test-dir build -C Release
```

The build copies `Chopper.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `Chopper.component` to `~/Library/Audio/Plug-Ins/Components/`. To check the AU, run `auval -v aumu Chop Mtrn`.

## License

Chopper's own source code is released under the [MIT License](../../LICENSE).

Built plug-ins also contain the JUCE framework. JUCE is fetched at build time and isn't part of this repository. It's dual-licensed under the [AGPLv3](https://www.gnu.org/licenses/agpl-3.0.en.html) or the commercial [JUCE 8 licence](https://juce.com/legal/juce-8-licence/), so a distributed binary has to satisfy one of those two.

The bundled fonts are under the SIL Open Font License 1.1: Racing Sans One ([licence](Resources/Fonts/OFL.txt)), Inter ([licence](../../modules/suite_ui/fonts/Inter-OFL.txt)) and JetBrains Mono ([licence](../../modules/suite_ui/fonts/JetBrainsMono-OFL.txt)).
