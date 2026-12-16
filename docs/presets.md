# Factory presets

The presets are compiled into the plug-in (`Source/Presets.cpp`). Hosts see them as programs, and Live shows the list in the device's preset menu. Each preset lists only the values that differ from Init. Every other parameter goes back to its default when a preset loads, so presets never inherit leftovers from the last sound. The current preset's name is saved with the set.

I checked each preset by rendering it with `KickerRender` at full velocity (44.1 kHz) and measuring it with the same script as `docs/reference-kicks.md`. The unit tests check every preset at 48 kHz: the peak has to stay below 0 dBFS, and the RMS has to be within 3 dB of Init.

| # | Preset | Tune | Decay (−60 dB) | Sweep / Time | Click (level / tone / length) | Drive | Tone | Level | Peak | RMS | −40 dB at |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 0 | Init | 55 Hz | 280 ms | 36 st / 25 ms | 50 % / 5 kHz / 8 ms | 30 % soft | 20 kHz | 0 dB | −1.0 | −8.6 | 234 ms |
| 1 | 808 Long | 48 Hz | 1200 ms | 14 st / 40 ms | 8 % / 5 kHz / 4 ms | 12 % soft | 20 kHz | 0 dB | −1.0 | −10.4 | 903 ms |
| 2 | 909 Punch | 57 Hz | 380 ms | 40 st / 18 ms | 70 % / 6 kHz / 6 ms | 35 % soft | 20 kHz | 0 dB | −1.0 | −8.3 | 324 ms |
| 3 | Techno Rumble | 50 Hz | 520 ms | 30 st / 30 ms | 35 % / 5 kHz / 8 ms | 70 % fold | 1.8 kHz | 0 dB | −1.0 | −7.8 | 519 ms |
| 4 | Hard Clip | 55 Hz | 320 ms | 36 st / 22 ms | 90 % / 5 kHz / 6 ms | 80 % hard | 20 kHz | −1.5 dB | −2.5 | −7.6 | 294 ms |
| 5 | Short Tight | 63 Hz | 190 ms | 36 st / 12 ms | 60 % / 8 kHz / 3 ms | 30 % soft | 20 kHz | 0 dB | −1.0 | −8.4 | 150 ms |
| 6 | Sub Boom | 42 Hz | 800 ms | 12 st / 50 ms | 3 % / 5 kHz / 8 ms | 10 % soft | 6 kHz | 0 dB | −1.0 | −10.8 | 609 ms |

Peak and RMS are in dBFS. Shape is 0 (sine) and Vel Sens is 70 % in every preset.

Notes:

- **808 Long** is modelled on the one long boom in the reference set (#31, which is about 870 ms to −40 dB).
- **Hard Clip** is pulled down 1.5 dB. Hard clipping makes it the densest preset, and without the cut it sat 2.5 dB above Init.
- **Long presets** (808 Long, Sub Boom) measure 2 dB quieter in RMS. Their energy is spread over a much longer tail, and they still peak at −1 dBFS.

## User presets

The preset menu (click the preset name) lists the factory presets, then your own presets sorted by name. Below them are **Save As…**, **Rename…** and **Delete…**. Rename and Delete only work while one of your presets is loaded. The `<` and `>` buttons step through the factory presets, then your presets, and wrap around.

- **Storage:** each user preset is one XML file, `<Name>.kickerpreset`, in `~/Library/Audio/Presets/mturnbo/Kicker`. The folder is created the first time you save. The file name is the preset name. Each file stores the format version, the plug-in version and the value of all 16 parameters. Files saved before Hold and Tail existed load with Hold at 0 and the tail off.
- **Names:** names are trimmed and can be up to 64 characters. They can't contain `/`, `\` or `:`, or start with a dot. They can't match a factory preset name or another of your presets, ignoring case. Saving under an existing name asks before replacing it.
- **Robustness:** files that can't be read are skipped. Parameters missing from a file go to their defaults, unknown ones are ignored, and out-of-range values are clamped.
- **Modified marker:** a `*` after the preset name means at least one parameter differs from the loaded or saved preset.
- **Sessions:** a Live set remembers which preset was loaded. If that user preset has since been deleted, the set keeps its own sound and shows the old name with a `*`. Deleting the current preset works the same way.
- **Host programs:** the VST3/AU program list contains only the factory presets, so it doesn't change when you add or remove your own presets.

