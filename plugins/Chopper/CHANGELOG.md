# Changelog

All notable changes to Chopper are documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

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

### Changed
- MIDI notes now play the pads; notes outside C1 to D#2 are ignored. Before, any note played the whole sample (MTU-84).
