# Changelog

All notable changes to Chopper are documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [0.1.0] - 2026-12-17

First release.

### Added
- New plug-in: Chopper, a sample chopper instrument (VST3, AU and standalone; `aumu Chop Mtrn`), built on the suite's shared `suite_ui` look (MTU-83).
- Load a sample with Load sample… or by dropping a file onto the window. WAV, AIFF, MP3, FLAC and Apple Lossless (ALAC in .m4a or .caf), mono or stereo, up to 10 s. A longer file is refused with a message, and the sample already loaded stays (MTU-83).
- Sample display: file name, length and sample rate, the waveform, and a timeline with ticks and second labels (MTU-83).
- Preview the loaded sample with transport buttons in the display, left of Load sample…: Rewind to the start, and Play, which turns into Pause while playing; Play continues from where it was paused, and the playhead stays where it paused. A MIDI-in light next to them shows notes from the host. A playhead moves across the waveform while it plays. Pausing and rewinding fade over 2 ms instead of clicking (MTU-83).
- The sample is saved inside the plug-in's state (losslessly, as FLAC), so a Live Set reopens with it even if the original file has been moved or deleted (MTU-83).
- 16 pads on MIDI notes C1 to D#2, laid out like a Drum Rack (pad 1 bottom left). Each pad plays its own slice of the sample, for now even 0.5 s chops from the start; pads past the end of the sample are empty. Notes start and stop on the exact sample. Each pad is monophonic, retriggering with a 2 ms fade; different pads overlap (MTU-84).
- Per-pad sound, as automatable parameters named "Pad n …": Pitch (±24 st, changes speed) and Fine (±100 ct), Direction (forward or reverse), Mode (one-shot, or gate with Fade out as the release), Choke group (Off, A, B or C: a hit cuts the other pads in its group), Vel Sens, Volume, Pan, Fade in, Fade out, and a low- or high-pass filter with Cutoff and Res (MTU-84).
- The PADS grid shows each pad's number, note, slice length and colour, with R and G for reversed and gate pads, and flashes on hits. Clicking a pad selects and plays it. The PITCH, PLAY, AMP and FILTER cards show the selected pad's settings, and its slice is highlighted on the waveform among the others' coloured regions (MTU-84).
- The pads' settings and slices are saved with the sample. Sets saved before the pads open with default settings and even chops (MTU-84).
- Beats (onsets) are found in a loaded sample, shown as thin lines on the waveform and counted in the header ("8 beats"). They're worked out again on load, not saved (MTU-85).
- Chop by clicking: an empty pad gets a slice on its first click, from where the pad below it ends to the next beat (0.5 s when no beat follows), so clicking pads 1 to 8 in order chops a loop on its beats (MTU-85).
- Drag the selected pad's slice on the waveform: its edges by their handles, or the whole slice by its middle. Slices are at least 5 ms long and stay inside the sample. A pad that's playing finishes its old slice; the next hit plays the new one (MTU-85).
- Snap to beats chip in the header, on by default and saved with the Set: dragged edges snap to beats within 8 px. Hold Command to place them freely (MTU-85).
- The header shows the selected pad, its note and slice, for example "PAD 6 · F1  1.25 s → 1.50 s  0.25 s", in the pad's colour (MTU-85).
- Right-click a pad and choose Clear slice to empty it (MTU-85).
- Zoom and scroll the waveform to fine-tune slices. Pinch, Command-scroll or the − / + / Fit buttons over the waveform zoom, from the whole sample down to 64 samples across, where the waveform is drawn sample by sample. A sideways swipe, Shift-scroll or the overview strip under the timeline (shown while zoomed in) scroll. Double-click the selected slice to frame it, or elsewhere to show the whole sample. Dragging a handle past the edge of the view scrolls it along. The timeline goes down to 0.1 ms ticks, and the header shows slice times to the millisecond while zoomed in. Snapping stays within 8 px on screen, so it reaches less far as you zoom in. The view isn't saved; a new sample shows whole (MTU-85).

- User presets: Save, Save As, Rename, Delete, Init and Reveal Presets in Finder from the preset menu, and the arrows step through presets by name. A preset holds the sample's audio (lossless FLAC), its slices, all 16 pads' settings and Snap to beats. Presets are stored one file each in `~/Library/Audio/Presets/mturnbo/Chopper` and load on the loader thread, so the audio never waits. A damaged, oversized or foreign file is refused with a message, and the current sound stays. The preset name shows a `*` when anything differs from the saved preset, and a Set remembers which preset it was on. Chopper has no factory presets (MTU-86).

### Changed
- A newly loaded sample gives pad 1 a slice up to the first beat and leaves the other pads empty, instead of even 0.5 s chops on every pad. Sets saved with chops keep them (MTU-85).
- MIDI notes now play the pads; notes outside C1 to D#2 are ignored. Before, any note played the whole sample (MTU-84).
