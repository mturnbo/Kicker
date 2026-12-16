# Kicker

[![CI](https://github.com/mturnbo/Kicker/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/mturnbo/Kicker/actions/workflows/ci.yml)

Kicker is a kick drum synthesizer instrument (VST3 and Audio Unit) for MacOS, built with JUCE. It builds kicks from scratch (oscillator, pitch envelope, amp envelope, click/transient, drive) and plays them from MIDI. Every MIDI note plays the same kick.

![Kicker plugin window](docs/ui-snapshot.png)

_The Kicker window: preset selector, waveform with pitch sweep, knob panels and the Play pad._

Current version: **0.10.0**. See [CHANGELOG.md](CHANGELOG.md).

## Build

Requires Xcode and CMake (`brew install cmake`). JUCE 8 and Catch2 are fetched automatically on first configure.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
ctest --test-dir build -C Release
```

The build copies `Kicker.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `Kicker.component` (Audio Unit, for Logic and other AU hosts) to `~/Library/Audio/Plug-Ins/Components/`. To check the AU, run `auval -v aumu Kckr Mtrn`. A standalone app is at `build/Kicker_artefacts/Release/Standalone/Kicker.app`.

To render one kick to a WAV file for listening or analysis: `build/KickerRender /tmp/kick.wav [hold=20 decay=300 tail=0.1 taildecay=1500 ...]`. Run it with no arguments for the list of names; an unknown name stops it with exit status 2 and no file.

To regenerate the UI snapshots at 2x scale, run `build/Tests/KickerTests "[snapshot]"`. It writes `/tmp/kicker_ui.png` (Techno Rumble) and `/tmp/kicker_ui_tail.png` (Sub Boom with a long tail); copy them to `docs/ui-snapshot.png` and `docs/ui-snapshot-tail.png`.

Presets: click the preset name for the menu. It has the factory presets, your own presets, and Save As…, Rename… and Delete…. Your presets are saved one file each (`<Name>.kickerpreset`) in `~/Library/Audio/Presets/mturnbo/Kicker`. Back up that folder to keep them. A `*` after the preset name means the sound has changed since the preset was loaded or saved. See [docs/presets.md](docs/presets.md).

Reference sound analysis: [docs/reference-kicks.md](docs/reference-kicks.md).

## Shared UI (suite_ui)

The look (colours, fonts, knobs, cards and the other controls) lives in a JUCE module at [`modules/suite_ui`](modules/suite_ui), so other instruments and effects can share it unchanged. It knows nothing about Kicker; Kicker's layout, displays and colour choices stay in `Source/`.

The module provides:
- `suite::colours`, `suite::palette` (violet, teal, yellow, orange, rose, blue, green, pink) and `suite::sizes`: the theme values.
- `suite::fonts`: Inter (UI text) and JetBrains Mono (values), embedded in the module under the SIL Open Font License (`fonts/*-OFL.txt`).
- `suite::SuiteLookAndFeel`: ring knobs in each control's accent colour, typed-value editors, popup menus, dialogs, scrollbars and tooltips.
- Components: `Header` (wordmark, `PresetPill`, version), `ModuleCard`, `KnobRow`, `SegmentedControl` (for a choice parameter), `FlowGlyph` (`>` and `+` between cards) and `PlayBar` (play button and MIDI-in light), plus `drawCard()` and `drawLegend()`.

To use it in a new plug-in:

```cmake
add_subdirectory(path/to/modules/suite_ui)
target_link_libraries(MyPlugin PRIVATE suite_ui)
```

```cpp
#include <suite_ui/suite_ui.h>

// In the editor:
suite::SuiteLookAndFeel lookAndFeel;              // setLookAndFeel (&lookAndFeel) in the constructor
suite::ModuleCard filter { 1, "Filter", suite::palette::teal };
suite::KnobRow cutoff { state, "cutoff", "Cutoff", suite::palette::teal };
filter.addRow (cutoff, suite::KnobRow::height);    // rows sit 62 px apart
```

Give each module of a plug-in its own palette colour, and keep a plug-in's wordmark font in the plug-in. The `SuiteUiStandalone` test builds the module with no Kicker code to keep it independent.

## Versioning

Kicker uses [Semantic Versioning](https://semver.org). The version lives in the `VERSION` file, and the build reads it from there for the plug-in bundle and the version shown in the header.

To release:
1. Update `VERSION`.
2. Move the `[Unreleased]` notes in `CHANGELOG.md` under a new version heading.
3. Update the version in this README.
4. After the change is merged, tag main with `vX.Y.Z`.

Version numbers mean:
- MAJOR: changes that break saved sets or presets (for example, renamed parameter IDs)
- MINOR: new features
- PATCH: fixes

## License

Kicker's own source code is released under the [MIT License](LICENSE).

Built plug-ins also contain the JUCE framework. JUCE is fetched at build time and isn't part of this repository. It's dual-licensed under the [AGPLv3](https://www.gnu.org/licenses/agpl-3.0.en.html) or the commercial [JUCE 8 licence](https://juce.com/legal/juce-8-licence/), so a distributed binary has to satisfy one of those two.

The bundled fonts are under the SIL Open Font License 1.1: Racing Sans One ([licence](Resources/Fonts/OFL.txt)), Inter ([licence](modules/suite_ui/fonts/Inter-OFL.txt)) and JetBrains Mono ([licence](modules/suite_ui/fonts/JetBrainsMono-OFL.txt)).
