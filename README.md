# Internet Reverb Explorer 6.0 — PTU Audio

A multi-mode VST3 reverb that looks like Internet Explorer 6 on Windows XP.
JUCE 8.0.15 + CMake, VST3 + Standalone, C++20. Same stack as goyslopper and WinRAR Compressor.

## Status

| Stage | State |
|---|---|
| 1. Project, parameters, state | done |
| 2. DSP, 8 algorithms | done, native tests pass (`Tests/RESULTS.md`) |
| 3. IE6 / XP interface | written, compiles (clang syntax check against JUCE). **Not built with MSVC and not seen on screen yet** |
| 4. Assets | 6 banners from the reference grid, 2 placeholders, icons cut from the mockup |
| 5. Presets | 44 factory presets in 10 categories, user presets, favorites |
| 6. DAW testing | **not done**: there is no MSVC on the development machine. Build with the workflow or `build-windows.ps1`, then check in FL Studio |

## Building

Windows, Visual Studio 2022 with "Desktop development with C++" (CMake included):

```powershell
.\build-windows.ps1            # Release
.\build-windows.ps1 Debug      # Debug
```

Result: `build\InternetReverbExplorer_artefacts\Release\VST3\Internet Reverb Explorer.vst3`.
Copy the whole `.vst3` folder to `C:\Program Files\Common Files\VST3` and rescan plug-ins.
JUCE is downloaded by CMake automatically.

GitHub Actions: `.github/workflows/main.yml` builds VST3 + Standalone on `windows-latest` and runs the DSP tests on Ubuntu
(on push to `master` or manually).

Linux / macOS: `./build.sh` (Release) or `./build.sh Debug`.

DSP tests, no JUCE needed:

```bash
cmake -S Tests -B build-tests -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests
./build-tests/dsp_tests renders     # also writes impulse responses as WAV files into ./renders
```

## Algorithms

All share building blocks (`Source/DSP`): power-of-two delay lines with Catmull-Rom interpolation, Schroeder all-passes,
an 8/16-line FDN with a Hadamard matrix, per-line RT60 gains and low-pass damping, early-reflection tap patterns,
LFOs (sine / triangle / smooth random), a two-grain pitch shifter, and a reverse chunker. The topologies differ:

| Algorithm | Structure | Character |
|---|---|---|
| Room | 24-tap stereo early reflections feeding a short 8-line FDN (7-27 ms) | short, realistic, reflection-heavy |
| Hall | 6 input all-passes, sparse early reflections, modulated 16-line FDN (31-113 ms) | dense, smooth, deep |
| Plate | Dattorro figure-of-eight tank (JAES 1997), modulated decay diffusers, 14 output taps | instantly dense, bright |
| Vintage | FDN at a reduced internal rate with 24 dB/oct anti-alias and reconstruction filters, word-length reduction; 1970s / 1980s / 1990s / Modern | band-limited, grainy, wobbly |
| Shimmer | long 16-line FDN with interval shifter + octave-down shifter in the loop, band-limited and smeared | ethereal, rising |
| Infinite | 6 long diffusers, 16-line FDN with 70-300 ms lines, decay x4, deep modulation, DC blockers, soft limiting, slow image rotation | huge, evolving, practically endless |
| Ambient | ring of 4 cross-fed modulated echo lines (150-520 ms) blurred by all-passes into an 8-line FDN, auto-pan | spatial echoes, atmospheric |
| Experimental | 12-grain cloud reading recent audio, FDN with a time-varying (still orthogonal) rotating matrix, reversed chunks fed back | reverse swells, granular, unusual |

Chain: input gate (Stop / bypass spillover / Freeze) → pre-delay (0-500 ms, smoothed) → low/high cut (SVF) →
engine → optional reverse → width (M/S) → output → equal-power dry/wet → bypass.

- **Algorithm changes** (also Quality and Vintage colour) crossfade over 0.6 s between two engine instances. The old tail keeps ringing while its input fades.
- **Freeze** ("Infinite" checkbox) makes the loop lossless and mutes the input. Fade time is set in Internet Options.
- **Bypass** has two modes in Internet Options: "Keep tail" (spillover) and "Cut tail" (fade to dry, then the engines stop and clear).
- **Safety:** any non-finite or runaway output resets the engines (counted under Diagnostics). `processBlock` does no allocation, file I/O or locking.

## Browser functions

| Element | Action |
|---|---|
| Address bar / Go | `reverb://room`, `hall`, `plate`, `vintage`, `shimmer`, `infinite`, `ambient`, `experimental`; a preset name (`reverb://hall/dream-hall`, `dream hall`). Unknown address: page "404 Space Not Found" (audio unaffected) |
| Back / Forward | history of pages: navigation, presets and every finished edit. They are both navigation and undo/redo. The drop-down arrows list the pages |
| Stop | no new sound enters the reverb, the tail rings out; click again to resume (Esc) |
| Refresh | re-rolls the random modulation (F5) |
| Home | goes to the start page (Internet Options > General) |
| Search | searches presets by name, category, tags and algorithm |
| Favorites | Organize Favorites: open, add current, remove, rename, delete. "My Presets" in the Explorer Bar shows favorites |
| History | every visited page with time; double-click to jump |
| Mail | exports the current preset to a `.irxp` file |
| Links » | quick menu with all sites and favorites |
| Explorer Bar | Reverb Sites = algorithms; My Presets = favorites (right click: rename / delete / remove); headers collapse |
| Throbber (Windows flag) | animates while algorithms crossfade |
| Status bar | status, current Decay, measured DSP load |
| Menus | File (open/save/export/rename/delete), Edit (undo/redo, copy/paste settings, find), View (go to, stop, refresh, text size = UI scale, visualizer scale), Favorites, Tools (search, history, Internet Options), Help |
| Caption buttons | minimise = 100 %, maximise = largest scale that fits, close = explains the window belongs to the DAW |
| `?` button | parameter help |

Internet Options has four tabs:
- **General:** home page, GUI scale, quality, keep Mix/Output when loading presets.
- **Reverb:** early/late, damping, diffusion, feedback, low/high cut, output.
- **Modulation:** on/off, rate, depth, stereo spread, shape, shimmer amount, pitch interval.
- **Advanced:** freeze fade, bypass tail, DSP quality, Vintage colour and grain, live diagnostics.

OK, Cancel and Apply work as follows: Cancel restores the state from when the window was opened or from the last Apply. Apply commits and adds a History page.

Controls that do nothing for the current algorithm are greyed out, with a tooltip that explains why.

GUI scale: 100 / 125 / 150 / 200 % (960×640 … 1920×1280), plus dragging the corner with a fixed aspect ratio. The scale is saved with the project.

## Parameters (automation IDs are stable)

`algorithm decay predelay size diffusion damping width mix lowcut highcut early late modrate moddepth feedback shimmer
pitch stereomod freeze reverse quality output modulation shimmeron vintagemode modshape grain tailmode freezefade bypass`

Ranges follow the specification: Decay 0.1-60 s, Pre-delay 0-500 ms, Size 0-200 %, Diffusion 0-100 %, Damping 500 Hz-20 kHz,
Width 0-200 %, Mix 0-100 %.

## Presets

There are 44 factory presets in these categories: Rooms, Halls, Plates, Vintage, Vocals, Drums, Ambient, Shimmer, Infinite and Experimental.
Examples: Small Bedroom, Studio Room, Cathedral, Dream Hall, Vocal Plate, 1980s Digital Hall, Warm Vintage, Cloud Shimmer,
Infinite Galaxy, Dark Ambient, Reverse Space.
They are also exposed to the DAW as programs.

User presets live in `%APPDATA%\PTU Audio\Internet Reverb Explorer\Presets\*.irxp` (XML), with `favorites.xml` beside them.
Global defaults (home page, scale, keep-mix) are stored in `settings.xml` one level up.

## Assets

`python -I tools/extract_assets.py` rebuilds everything from `Assets/source/`.

- `Assets/Banners/{room,hall,plate,vintage,shimmer,infinite}.png` are separate 1069×223 crops of the reference grid, with their original text.
- **Missing assets:**
  - `ambient.png` and `experimental.png` are procedural PLACEHOLDERS labelled "(placeholder art)". Real artwork is still needed.
  - All banners are below the recommended 1200×320, because the source grid is that size.
- `Assets/Icons/*` (toolbar icons, IE logos, Windows flag, folder, star, globe, header) are cut from the mockup.
- Knobs, window chrome, task panes, buttons and the visualiser are drawn in code.
- The IE logo and the Windows flag are Microsoft trademarks taken from the reference. Replace them before any public distribution.

## Known limitations

- Not compiled with MSVC on this machine and never loaded in a DAW. Real UI behaviour and FL Studio compatibility are unverified.
- Reverse (global or Experimental) plays chunks backwards, so by its nature it adds a delay of one chunk (120-720 ms). This delay is not reported as latency.
- Size changes slide the delay lines and briefly bend the pitch (Doppler), like most algorithmic reverbs.
- Decay in Ambient and Experimental sets the FDN part. Echo and loop regeneration is set by Feedback.
- Measured DSP load in the native build (zig/clang -O2, Ryzen 5 3500U laptop, 48 kHz stereo, one core): Plate ≈2 %, Vintage ≈3 %, Experimental ≈3-4 %, Ambient/Infinite/Shimmer ≈5-9 %, Room/Hall ≈10 %. MSVC builds will differ. The status bar shows the live measurement.
