# Kicker

Kicker is a kick drum synthesizer VST3 instrument for Ableton Live on macOS, built with JUCE. It builds kicks from scratch (oscillator, pitch envelope, amp envelope, click/transient, drive) and plays them from MIDI. Status: planning.

## Build

Requires Xcode and CMake (`brew install cmake`). JUCE 8 and Catch2 are fetched automatically on first configure.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
ctest --test-dir build -C Release
```

The build copies `Kicker.vst3` to `~/Library/Audio/Plug-Ins/VST3/`. A standalone app is at `build/Kicker_artefacts/Release/Standalone/Kicker.app`.

To render one kick to a WAV file for listening or analysis: `build/KickerRender /tmp/kick.wav [decay=300 sweep=36 ...]`.

A snapshot of the editor is in [docs/ui-snapshot.png](docs/ui-snapshot.png). To regenerate it at `/tmp/kicker_ui.png`, run `build/Tests/KickerTests "[snapshot]"`.

Reference sound analysis: [docs/reference-kicks.md](docs/reference-kicks.md).
