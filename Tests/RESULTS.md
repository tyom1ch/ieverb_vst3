# Test results

Date: 2026-11-12. Native build: zig 0.17 (clang 22) -O2, x86_64-windows-gnu, Ryzen 5 PRO 3500U.
Command: `dsp_tests renders` (Tests/dsp_tests.cpp, 137 checks).

```
== Impulse responses (48 kHz, wet only)
algorithm         RT60  centroid  density   corrLR   early%     energy
Room              0.69      6671     1.00     0.06     93.6      2.327
Hall              2.39      6287     1.00    -0.10     46.8      2.042
Plate             2.64      6659     1.00    -0.02     15.3      0.945
Vintage           2.11      3398     1.00    -0.09     33.1      1.205
Shimmer           2.67      5588     1.00     0.11     13.9      0.958
Infinite         25.67      3942     1.00     0.00      0.7      2.365
Ambient           2.88      4818     0.51    -0.05      0.8      1.300
Experimental      2.89      6975     0.78    -0.13      7.2      1.238
== Decay parameter tracks RT60 (Hall)
  decay 0.5 s -> RT60 0.59 s
  decay 2.0 s -> RT60 1.92 s
  decay 8.0 s -> RT60 7.61 s
== Stability at extreme settings (20 s noise bursts)
== Freeze holds energy (10 s)
  Hall      energy change 2 s -> 10 s: -0.4 dB
  Plate     energy change 2 s -> 10 s: -1.3 dB
  Infinite  energy change 2 s -> 10 s: -0.9 dB
  Room      energy change 2 s -> 10 s: -0.2 dB
== Silence, denormals and decay to zero
== Host block size independence
  Hall         max diff 512 vs 37: 0.00e+00
  Vintage      max diff 512 vs 37: 0.00e+00
  Experimental max diff 512 vs 37: 0.00e+00
== Algorithm switching and automation are click-free
  max step steady 0.0542, while switching/automating 0.0710
== Bypass policies, mono, sample rates
   44100 Hz: RT60 2.40 s
   96000 Hz: RT60 2.35 s
  192000 Hz: RT60 2.34 s

137 checks, 0 failures
```

## CPU (one core, 48 kHz stereo, 256-sample blocks, noise input)

```
Quality Low
  Room           5.00 % of one core (48 kHz stereo)
  Hall           6.27 % of one core (48 kHz stereo)
  Plate          1.30 % of one core (48 kHz stereo)
  Vintage        2.60 % of one core (48 kHz stereo)
  Shimmer        6.56 % of one core (48 kHz stereo)
  Infinite       4.53 % of one core (48 kHz stereo)
  Ambient        4.79 % of one core (48 kHz stereo)
  Experimental   3.04 % of one core (48 kHz stereo)
Quality Medium
  Room           9.05 % of one core (48 kHz stereo)
  Hall          10.11 % of one core (48 kHz stereo)
  Plate          2.47 % of one core (48 kHz stereo)
  Vintage        3.04 % of one core (48 kHz stereo)
  Shimmer        7.90 % of one core (48 kHz stereo)
  Infinite       8.84 % of one core (48 kHz stereo)
  Ambient        5.51 % of one core (48 kHz stereo)
  Experimental   3.99 % of one core (48 kHz stereo)
Quality High
  Room           9.86 % of one core (48 kHz stereo)
  Hall          10.54 % of one core (48 kHz stereo)
  Plate          2.25 % of one core (48 kHz stereo)
  Vintage        2.75 % of one core (48 kHz stereo)
  Shimmer        6.42 % of one core (48 kHz stereo)
  Infinite       5.82 % of one core (48 kHz stereo)
  Ambient        6.00 % of one core (48 kHz stereo)
  Experimental   3.32 % of one core (48 kHz stereo)
```

## What the checks cover

- Impulse responses of all 8 algorithms: finite, bounded, have a tail, decorrelated stereo. WAVs are in `renders/`.
- RT60 (Schroeder T20) matches Decay for Room/Hall/Plate (±40 %); Hall tracks 0.5 / 2 / 8 s.
- Every pair of algorithms differs in RT60, brightness, early-energy share, density or correlation.
- Stability: 20 s of noise bursts at Decay 60 s, Size 0 and 200 %, Feedback/Shimmer/Mod 100 %, ±24 st pitch, early/late +6 dB,
  every Vintage colour and Quality: no NaN/Inf, peak below 12, no energy growth.
- Freeze keeps the tail energy within -6..+3 dB over 8 s (Hall, Plate, Infinite, Room).
- Silence stays exactly silent; short decays die below -80 dB.
- Output identical for host blocks of 512 and 37 samples.
- Switching algorithms every 1.5 s while automating Decay, Mix, Width, Size and Pre-delay: the largest sample step stays within
  1.5x the largest steady-state step of any algorithm (no clicks).
- Bypass "cut tail" goes fully dry; "keep tail" lets the reverb ring; mono processing; 44.1 / 96 / 192 kHz.

## Not tested here

- MSVC build and the GUI on screen.
- Loading in FL Studio or another DAW, automation recording, project save/reload, several instances.
