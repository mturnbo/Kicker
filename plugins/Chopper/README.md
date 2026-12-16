# Chopper

Chopper is a sample chopper instrument (VST3 and Audio Unit) for macOS, built with JUCE. It is part of the [Neon Spectrum](../../README.md) suite. You load one sample, cut it into segments and play each segment from a MIDI pad.

Current version: **0.1.0** (in development). See [CHANGELOG.md](CHANGELOG.md).

What works so far: loading a sample (Load sample… or drag and drop; WAV, AIFF, MP3, FLAC or Apple Lossless (.m4a or .caf), mono or stereo, up to 10 s) and showing it with its waveform and a timeline. Any MIDI note plays the whole sample one-shot (velocity sets the level). To audition, use the Rewind and Play/Pause buttons next to Load sample…; Pause holds the playhead, and Play continues from there. The sample is saved inside the plug-in's state, so a saved Live Set keeps it even if the file moves. The pads and segments come next. Chopper has no factory presets.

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
