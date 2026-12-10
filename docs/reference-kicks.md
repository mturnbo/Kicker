# Reference kick analysis

I measured the 50 WAV files in `Kicks PAO` (44.1 kHz, mono-summed) with a throwaway Python script. That folder is outside the repo, and no audio from it is copied here. These numbers are only for tuning Kicker's parameter ranges and defaults.

## Method

- **Onset**: the first sample above 5% of peak. All times below count from there.
- **Peak / RMS**: in dBFS. RMS covers the onset up to the −40 dB point.
- **Decay −40 dB**: the last point where a 5 ms RMS envelope is within 40 dB of its maximum.
- **Pitch**: zero crossings of a 600 Hz low-passed copy give a cycle-by-cycle frequency.
  - **Tail f0**: the median frequency from 80 ms until the envelope drops 30 dB.
  - **Start**: the highest frequency in the first two cycles. The 600 Hz low-pass and the transient make this rough, and values above about 500 Hz are not reliable.
  - **Sweep**: log2(start / tail), in octaves.
  - **Settle**: the first time 4 cycles in a row stay within 10% of the tail f0. It shows "—" where the pitch keeps drifting or the tail is too short to measure.
- **Click**: energy above 2 kHz in the first 15 ms, relative to all energy in that window. Around −15 dB or higher is an audible click. Around −30 dB or lower is a clean sine-style attack.

## Summary

| Measure | Min | 25% | Median | 75% | Max |
|---|---|---|---|---|---|
| Length (ms) | 147 | 261 | 319 | 355 | 980 |
| RMS (dBFS) | −13.8 | −10.2 | −8.5 | −7.3 | −5.6 |
| Decay to −40 dB (ms) | 110 | 175 | 227 | 269 | 868 |
| Tail f0 (Hz) | 42.7 | 52.1 | 54.6 | 56.9 | 117.2 |
| Sweep start (Hz) | 68 | 214 | 307 | 417 | (unreliable >500) |
| Sweep (octaves) | 0.3 | 1.9 | 2.5 | 2.9 | 4.3 |
| Settle time (ms, n=25) | 71 | 92 | 118 | 127 | 134 |
| Click (dB HF ratio) | −42.7 | −19.4 | −16.4 | −14.2 | −4.9 |

Takeaways:

- **Tune**: the kicks are tightly clustered around **52–57 Hz**, which is roughly A1 (55 Hz). Only a few go below 45 Hz or above 70 Hz. The two highest (108 and 117 Hz) are tom-like.
- **Sweep**: typically **2–3 octaves**, starting at about 200–420 Hz. The pitch settles in roughly **90–130 ms**.
- **Decay**: short. The median is **≈230 ms** to −40 dB, and most fall between 175 and 270 ms. Only #31 (an 808-style boom of about 870 ms) is long.
- **Click**: 18 of 50 have a clear click (> −15 dB). Most have some transient. Only a handful (#20, #22, #31, #40) are clean.
- **Loudness**: the peaks are all at about 0 dBFS, and the RMS of about −8.5 dB is hot for a decaying sine. That points to saturation or clipping, so Drive should be audible by default.

## Suggested parameters

The pitch envelope is exponential in log-frequency: `f(t) = tune · 2^(sweep · e^(−t/τ))`. To land within 10% of the tail f0 from a 2.5-octave start takes about 2.9 τ, so the measured ~118 ms settle time means **τ ≈ 40 ms**.

| Parameter | Range | Default | Notes |
|---|---|---|---|
| Tune | 30–120 Hz | 55 Hz | Tail pitch. Every MIDI note plays this same pitch. |
| Sweep | 0–48 st (0–4 oct) | 30 st (2.5 oct) | Starting offset above Tune |
| Sweep Time | 5–300 ms (τ) | 40 ms | Skewed so the short end gets more of the knob |
| Decay | 50–1500 ms (to −40 dB) | 230 ms | Exponential amp envelope |
| Click | 0–100 % | 30 % | Short noise/impulse burst (~2–10 ms) mixed at the start |
| Drive | 0–24 dB | 6 dB | tanh soft-clip with output gain compensation |

## Rendered default vs. reference

`KickerRender` (built alongside the plug-in) renders one kick with the default `KickParams` to a WAV file. I ran it with `build/KickerRender /tmp/kicker_default.wav` and measured the result with the same script used for the reference files. The results match at 44.1, 48 and 96 kHz.

The first defaults, derived above, came out too dull and too short. The pitch was still gliding when the tail measurement started (63.7 Hz measured), the decay was 175 ms, and there was almost no click energy. I adjusted the defaults with a small parameter grid until the render landed near the reference medians:

| Measure | Reference median | First defaults | Final defaults |
|---|---|---|---|
| Peak (dBFS) | ≈0 | −1.0 | −1.0 (fixed −1 dB headroom) |
| RMS (dBFS) | −8.5 | −9.9 | −8.6 |
| Decay to −40 dB (ms) | 227 | 175 | 234 |
| Tail f0 (Hz) | 54.6 | 63.7 | 56.0 |
| Sweep start (Hz) | 307 | 250 | 325 |
| Sweep (octaves) | 2.5 | 1.97 | 2.53 |
| Settle (ms) | 118 | 91 | 85 |
| Click (dB HF ratio) | −16.4 | −33.0 | −23.2 |

Final defaults, which live in `Source/Parameters.h`:

| Parameter | First | Final | Why |
|---|---|---|---|
| Decay (−60 dB point) | 230 ms | 280 ms | Kicker's Decay is the −60 dB time. The reference figure is the −40 dB time. |
| Sweep | 30 st | 36 st | Brings the measured start pitch and sweep up to the reference |
| Sweep Time (τ) | 40 ms | 25 ms | With 40 ms the tail was still about 5 Hz sharp at 80–150 ms. The reference kicks drop faster and then sit on the note. |
| Click Level | 30 % | 50 % | |
| Click Length | 4 ms | 8 ms | Together with the level change, moves the click from −33 to −23 dB |
| Drive | 15 % | 30 % | Matches the reference RMS (dense, saturated body) |

Unchanged: Tune 55 Hz, Shape 0 (sine), Click Tone 5 kHz, Tone 20 kHz, Level 0 dB, Vel Sens 70 %.

Notes:

- **Sweep Time** is the time constant τ of the pitch envelope, `f = Tune · 2^(Sweep/12 · e^(−t/τ))`. The pitch is within 10% of Tune after about `τ · ln(Sweep_oct / 0.1375)`, which is roughly 3–3.4 τ.
- **Settle** comes out shorter than the reference median, and **Click** stays lower. Matching the click metric exactly would take either a much louder noise burst or hard clipping. The reference value also includes saturation harmonics of the body, so I left some headroom for the Drive and Click knobs instead.

## Per-file results

| File | Len ms | Peak dB | RMS dB | Decay −40 ms | Tail f0 Hz | Start Hz | Sweep oct | Settle ms | Click dB |
|---|---|---|---|---|---|---|---|---|---|
| Kick PAO.wav | 304 | -0.1 | -12.4 | 224 | 56.7 | 416 | 2.87 | 112 | -9.7 |
| Kick PAO (1).wav | 395 | -0.0 | -6.8 | 264 | 55.1 | 259 | 2.23 | 118 | -17.0 |
| Kick PAO (2).wav | 274 | 0.0 | -8.6 | 195 | 53.5 | 286 | 2.42 | 127 | -20.6 |
| Kick PAO (3).wav | 375 | -0.0 | -7.8 | 299 | 49.6 | 417 | 3.07 | 130 | -27.0 |
| Kick PAO (4).wav | 285 | -0.2 | -11.0 | 234 | 62.8 | 430 | 2.78 | 132 | -16.5 |
| Kick PAO (5).wav | 531 | -0.0 | -10.0 | 319 | 54.2 | 479 | 3.15 | 123 | -16.3 |
| Kick PAO (6).wav | 199 | -0.2 | -7.4 | 125 | — | 522 | — | — | -4.9 |
| Kick PAO (7).wav | 267 | -0.0 | -8.9 | 170 | 49.3 | 315 | 2.68 | — | -9.0 |
| Kick PAO (8).wav | 337 | -0.0 | -10.9 | 249 | 51.7 | 230 | 2.15 | 86 | -22.1 |
| Kick PAO (9).wav | 318 | -0.4 | -13.7 | 304 | 74.5 | 213 | 1.52 | — | -15.5 |
| Kick PAO (10).wav | 445 | -0.4 | -8.2 | 269 | 54.0 | 281 | 2.38 | 133 | -17.1 |
| Kick PAO (11).wav | 309 | -0.0 | -7.9 | 175 | 54.7 | 307 | 2.49 | 127 | -14.6 |
| Kick PAO (12).wav | 353 | 0.0 | -7.7 | 259 | 42.7 | 252 | 2.56 | 109 | -16.9 |
| Kick PAO (13).wav | 259 | -0.4 | -7.3 | 165 | 58.0 | 390 | 2.75 | — | -22.6 |
| Kick PAO (14).wav | 297 | 0.0 | -8.0 | 205 | 56.0 | 259 | 2.21 | 110 | -18.0 |
| Kick PAO (15).wav | 389 | 0.0 | -9.0 | 294 | 55.4 | 173 | 1.64 | 90 | -15.0 |
| Kick PAO (16).wav | 353 | -0.1 | -10.2 | 284 | 52.2 | 392 | 2.91 | — | -15.9 |
| Kick PAO (17).wav | 321 | -0.0 | -5.8 | 125 | — | 587 | — | — | -15.5 |
| Kick PAO (18).wav | 335 | -0.0 | -10.7 | 294 | 61.6 | 250 | 2.02 | — | -27.2 |
| Kick PAO (19).wav | 314 | -1.6 | -8.8 | 269 | 53.7 | 195 | 1.86 | — | -14.0 |
| Kick PAO (20).WAV | 609 | -0.0 | -10.4 | 314 | 50.7 | 197 | 1.96 | 72 | -29.9 |
| Kick PAO (21).wav | 147 | -0.4 | -6.7 | 145 | 58.0 | 390 | 2.75 | — | -22.6 |
| Kick PAO (22).wav | 236 | -0.0 | -9.6 | 234 | 54.5 | 308 | 2.50 | 111 | -31.5 |
| Kick PAO (23).wav | 355 | -0.0 | -6.7 | 229 | 55.8 | 410 | 2.88 | — | -13.4 |
| Kick PAO (24).wav | 296 | 0.0 | -8.2 | 220 | 57.5 | 328 | 2.51 | — | -12.5 |
| Kick PAO (25).wav | 235 | -0.0 | -8.0 | 175 | 54.7 | 307 | 2.49 | — | -14.6 |
| Kick PAO (26).wav | 304 | -0.1 | -5.6 | 215 | 45.5 | 558 | 3.62 | 92 | -9.9 |
| Kick PAO (27).wav | 154 | -0.0 | -6.9 | 115 | — | 531 | — | — | -16.5 |
| Kick PAO (28).wav | 482 | -0.0 | -10.0 | 429 | 54.3 | 263 | 2.28 | 126 | -14.7 |
| Kick PAO (29).wav | 412 | -0.4 | -8.1 | 264 | 54.0 | 461 | 3.09 | 134 | -16.8 |
| Kick PAO (30).wav | 158 | 0.0 | -7.3 | 110 | — | 227 | — | — | -15.8 |
| Kick PAO (31).WAV | 980 | -0.0 | -5.7 | 868 | 50.3 | 68 | 0.43 | 92 | -41.8 |
| Kick PAO (32).wav | 238 | -0.1 | -8.6 | 135 | 44.7 | 137 | 1.61 | — | -15.9 |
| Kick PAO (33).wav | 324 | 0.0 | -6.8 | 249 | 66.2 | 479 | 2.86 | 126 | -13.0 |
| Kick PAO (34).wav | 248 | -0.0 | -9.4 | 150 | 44.8 | 179 | 2.00 | — | -11.9 |
| Kick PAO (35).wav | 281 | -0.2 | -7.6 | 190 | 55.5 | 375 | 2.75 | — | -19.1 |
| Kick PAO (36).wav | 325 | -0.0 | -9.7 | 205 | 67.4 | 84 | 0.32 | — | -25.0 |
| Kick PAO (37).wav | 214 | 0.0 | -9.1 | 165 | 52.9 | 169 | 1.68 | 90 | -14.7 |
| Kick PAO (38).wav | 190 | -0.0 | -7.1 | 115 | — | 531 | — | — | -16.5 |
| Kick PAO (39).wav | 250 | -0.0 | -11.6 | 190 | 69.8 | 197 | 1.50 | — | -19.5 |
| Kick PAO (40).wav | 194 | -0.7 | -8.2 | 115 | — | 187 | — | — | -42.7 |
| Kick PAO (41).wav | 364 | -0.0 | -13.8 | 215 | 108.2 | 186 | 0.78 | — | -18.6 |
| Kick PAO (42).wav | 349 | -0.0 | -10.7 | 274 | 50.0 | 540 | 3.43 | — | -8.1 |
| Kick PAO (43).wav | 492 | -0.0 | -11.5 | 254 | 117.2 | 416 | 1.83 | — | -11.0 |
| Kick PAO (44).wav | 326 | -0.8 | -8.7 | 269 | 52.9 | 252 | 2.25 | 71 | -20.9 |
| Kick PAO (45).wav | 342 | -0.0 | -6.5 | 229 | 55.3 | 407 | 2.88 | — | -15.0 |
| Kick PAO (46).wav | 303 | -0.0 | -8.5 | 224 | 53.3 | 216 | 2.02 | 129 | -11.2 |
| Kick PAO (47).wav | 333 | -2.5 | -12.3 | 269 | 56.7 | 1130 | 4.32 | 119 | -16.4 |
| Kick PAO (48).wav | 339 | -0.0 | -6.9 | 205 | 54.9 | 208 | 1.92 | 86 | -17.4 |
| Kick PAO (49).wav | 646 | 0.0 | -12.7 | 399 | 49.4 | 719 | 3.86 | 125 | -11.7 |
