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

Reference sound analysis: [docs/reference-kicks.md](docs/reference-kicks.md).
