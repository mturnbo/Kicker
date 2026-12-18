# Presets

Chopper has no factory presets: every preset is your own. A preset holds everything about the current sound:

- the sample's audio, losslessly as 24-bit FLAC, with its file name and original sample rate;
- all 16 pads' slices, to full precision, so each slice comes back on exactly the same sample;
- all 16 pads' settings (the 208 automatable parameters);
- Snap to beats.

The beats Chopper finds in the sample aren't stored. They're found again when the preset loads.

## The preset menu

Click the preset name in the header for the menu:

- **Your presets**, sorted by name ("Loop 2" before "Loop 10"), with a tick by the current one. Choosing one loads it.
- **Save** writes the current sound over the current preset. It's only available while one of your presets is loaded.
- **Save As…** asks for a name. Saving under an existing name asks before replacing it.
- **Rename…** and **Delete…** act on the current preset. Delete removes the file but keeps the sound, and the name then shows with a `*`.
- **Init** clears the sample and the slices, returns every pad to its default settings and turns Snap to beats on.
- **Reveal Presets in Finder** opens the presets folder.

The `<` and `>` arrows step through your presets and wrap around. From Init, `>` loads the first preset and `<` loads the last.

A `*` after the name means something differs from the preset as it was loaded or saved: a pad's setting, a slice, the sample or Snap to beats. With no preset loaded, the pill shows **Init**.

## Storage

Each preset is one XML file, `<Name>.chopperpreset`, in `~/Library/Audio/Presets/mturnbo/Chopper`. The folder is created the first time you save. Back it up to keep your presets.

- **Size:** a file holds the whole sample, so a 10 s stereo loop makes a preset of a few megabytes.
- **Contents:** each file stores the preset format version, the Chopper version that wrote it, and the same state a Live Set saves.
- **Files added in the Finder:** the menu rescans the folder each time it opens, so files you add, rename or remove there show up.
- **Skipped files:** files with a name Chopper wouldn't write, such as `Init`, are skipped.

## Names

Names are trimmed and can be up to 64 characters. They can't contain `/`, `\` or `:`, or start with a dot. **Init** is reserved for "no preset". Two presets can't share a name, ignoring case.

## Loading safely

A preset is read, checked and decoded on Chopper's loader thread, then swapped in on the message thread. The audio thread never waits for it. Loading a preset marks the Set as changed, so Live offers to save it.

A preset is refused with a message under the waveform, and the current sound is kept, when:

- the file is larger than any preset can be (more than the largest sample's FLAC data, plus 4 MB);
- it isn't XML, or isn't a Chopper preset;
- it was saved by a newer preset format;
- its audio is damaged, longer than 10 s, or at a sample rate Chopper doesn't support.

## Sets

A Live Set remembers which preset was loaded and keeps its own copy of the sound. If you change the preset file later, the Set doesn't change. A Set reopens unmodified: the `*` compares against the Set as it was saved. If the preset's file has gone, the name shows with a `*`.
