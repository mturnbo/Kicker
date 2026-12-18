# Neon Spectrum

[![CI](https://github.com/mturnbo/neon-spectrum/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/mturnbo/neon-spectrum/actions/workflows/ci.yml)

Neon Spectrum is a suite of instruments and effects (VST3 and Audio Unit) for macOS, built with JUCE. All plug-ins live in this one repository, share one build, and share the look and code in `modules/`.

| Plug-in | What it is | Version |
| --- | --- | --- |
| [Kicker](plugins/Kicker) | Kick drum synthesizer | 0.10.0 |
| [Chopper](plugins/Chopper) | Sample chopper | 0.1.0 |
| [Rumbler](plugins/Rumbler) | Mono bass synth with Squelch, Body and Sub layers | 0.1.0 (in progress) |

## Layout

```
CMakeLists.txt      one build for the whole suite
cmake/              pinned JUCE and Catch2 versions, suite_add_plugin()
modules/suite_ui/   shared look: theme, fonts, knobs, cards, header, play bar
plugins/<Name>/     one folder per plug-in, with its own VERSION, CHANGELOG, Source, Tests and docs
tests/              tests for the shared modules on their own
```

## Building

Requires Xcode and CMake (`brew install cmake`). JUCE 8 and Catch2 are fetched once, automatically, on first configure.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release -j
ctest --test-dir build -C Release
```

This builds and tests every plug-in, and copies each one into `~/Library/Audio/Plug-Ins/VST3/` and `~/Library/Audio/Plug-Ins/Components/`. Each plug-in's build output is under `build/plugins/<Name>/`.

To work on one plug-in, build its targets (`--target Kicker_VST3 Kicker_AU`), or configure only that plug-in with `-DSUITE_PLUGINS=Kicker`.

Options: `SUITE_COPY_PLUGINS` (default ON; CI turns it off), `SUITE_BUILD_TESTS` (default ON), `SUITE_LTO_CACHE_DIR` (the ThinLTO link cache) and `SUITE_PLUGINS`.

## Shared modules

The look (colours, fonts, knobs, cards and the other controls) lives in a JUCE module at [`modules/suite_ui`](modules/suite_ui), so other instruments and effects can share it unchanged. It knows nothing about any one plug-in; each plug-in's layout and displays stay in its own `Source/`.

The module provides:
- `suite::colours`, `suite::palette` (violet, teal, yellow, orange, rose, blue, green, pink) and `suite::sizes`: the theme values.
- `suite::fonts`: Inter (UI text) and JetBrains Mono (values), embedded in the module under the SIL Open Font License (`fonts/*-OFL.txt`).
- `suite::SuiteLookAndFeel`: ring knobs in each control's accent colour, typed-value editors, popup menus, dialogs, scrollbars and tooltips.
- Components: `Header` (wordmark, `PresetPill`, version), `ModuleCard`, `KnobRow`, `SegmentedControl` (for a choice parameter), `FlowGlyph` (`>` and `+` between cards) and `PlayBar` (play button and MIDI-in light), plus `drawCard()` and `drawLegend()`.

To use it in a plug-in (the top-level build already adds the module):

```cmake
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

Give each module of a plug-in its own palette colour, and keep a plug-in's wordmark font in the plug-in. The `SuiteUiStandalone` test in `tests/` builds the module with no plug-in code to keep it independent.

## Adding a plug-in

1. Create `plugins/<Name>/` with a `VERSION` file (start at `0.1.0`), a `CHANGELOG.md`, `Source/` and `Tests/`.
2. In its `CMakeLists.txt`, call `project(<Name> VERSION ...)` from the `VERSION` file, then `suite_add_plugin(<Name> ...)` with the plug-in's name, formats and a new four-letter `PLUGIN_CODE`. Always use `PLUGIN_MANUFACTURER_CODE Mtrn` and `COMPANY_NAME "mturnbo"`. See `plugins/Kicker/CMakeLists.txt`.
3. Link `suite_ui` for the shared look. The top-level build picks the folder up automatically.
4. Add the plug-in to the table above and to CI's validation steps.

Once a plug-in has been released, never change its `PRODUCT_NAME`, `COMPANY_NAME` or `PLUGIN_CODE`. Hosts such as Ableton Live identify a plug-in by them, so a change loses its instances in saved Sets.

## Versioning and releases

Each plug-in has its own version in `plugins/<Name>/VERSION` and its own `CHANGELOG.md`, following [Semantic Versioning](https://semver.org). Releases are tagged per plug-in as `<name>/vX.Y.Z`, for example `kicker/v1.0.0`. Kicker's tags up to `v0.10.0` come from before the move to this repository.

## License

The suite's own source code is released under the [MIT License](LICENSE).

Built plug-ins also contain the JUCE framework. JUCE is fetched at build time and isn't part of this repository. It's dual-licensed under the [AGPLv3](https://www.gnu.org/licenses/agpl-3.0.en.html) or the commercial [JUCE 8 licence](https://juce.com/legal/juce-8-licence/), so a distributed binary has to satisfy one of those two.

Bundled fonts are under the SIL Open Font License 1.1; each font's licence sits next to it.
