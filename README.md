# Kicker

Kicker is a kick drum synthesizer VST3 instrument for Ableton Live on macOS, built with JUCE. It builds kicks from scratch (oscillator, pitch envelope, amp envelope, click/transient, drive) and plays them from MIDI. Every MIDI note plays the same kick.

Status: v1 is built. It has the sound engine, 13 automatable parameters, 7 factory presets and its own UI. Final sound tuning in Ableton is still to do.

![Kicker plugin window](docs/ui-snapshot.png)

_The Kicker window: preset selector, waveform with pitch sweep, knob panels and the Play pad._

## Build

Requires Xcode and CMake (`brew install cmake`). JUCE 8 and Catch2 are fetched automatically on first configure.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
ctest --test-dir build -C Release
```

The build copies `Kicker.vst3` to `~/Library/Audio/Plug-Ins/VST3/`. A standalone app is at `build/Kicker_artefacts/Release/Standalone/Kicker.app`.

To render one kick to a WAV file for listening or analysis: `build/KickerRender /tmp/kick.wav [decay=300 sweep=36 ...]`.

To regenerate the UI snapshot at `/tmp/kicker_ui.png` (2x scale), run `build/Tests/KickerTests "[snapshot]"`, then copy it to `docs/ui-snapshot.png`.

Reference sound analysis: [docs/reference-kicks.md](docs/reference-kicks.md).
