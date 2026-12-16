# Changelog

All notable changes to Chopper are documented here. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- New plug-in: Chopper, a sample chopper instrument (VST3, AU and standalone; `aumu Chop Mtrn`), built on the suite's shared `suite_ui` look (MTU-83).
- Load a sample with Load sample… or by dropping a file onto the window. WAV, AIFF and MP3, mono or stereo, up to 10 s. A longer file is refused with a message, and the sample already loaded stays (MTU-83).
- Sample display: file name, length and sample rate, the waveform, and a timeline with ticks and second labels (MTU-83).
- The sample is saved inside the plug-in's state (losslessly, as FLAC), so a Live Set reopens with it even if the original file has been moved or deleted (MTU-83).
