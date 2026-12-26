<p align="center"><img src="packaging/icon/tailchaser-256.png" width="120" alt="Tail Chaser logo"></p>

# Tail Chaser

Free and open source tail cleaner for Linux, Windows and macOS (VST3 and standalone app) by Studio 87. It finds the tails of reverbs, delays and rooms and fades them out, so the hits stay and the mix gets tighter. No AI.

<p align="center"><img src="docs/screenshot.png" width="900" alt="Tail Chaser window"><br><sub>The real plugin window.</sub></p>

**[Download the latest release](https://github.com/SpeakingColors/TailChaser/releases)** (test builds: measured, not yet tried in many DAWs). [Manual (PDF)](docs/TailChaser-manual.pdf)

## What it does
- Finds tails by itself while you play, in 1 to 4 frequency bands. Held notes and new hits are left alone.
- Auto listens to your track, sets the knobs and says why. Undo puts them back.
- Removes delay repeats and learns the delay time.
- Shows the last eight seconds like a clip, with the removed part in pink. Hear only what was removed.
- Center keeps the dry middle and clears the wide reverb. Keep, Fade and Echo time can follow your tempo.
- Clean a file: drop a wav, get a cleaned copy.

## Install
One zip for all systems. Linux: open the `linux` folder and double click `TailChaser-Setup`. Windows: run the `.exe`. macOS: open the `.pkg`. Details, removing and the "unknown publisher" warning: `INSTALL.txt`. Works offline.

## Build
`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build` (JUCE is fetched by CMake). `core/` holds the original core in JavaScript; `engine_test` checks that the plugin makes the same cuts. Playable mockup: `docs/mockup/index.html`.

## Privacy and licence
No telemetry, no network, no data collected. AGPL-3.0-or-later; the logo is not included, see LOGO.txt. Fonts: Barlow Condensed and JetBrains Mono (OFL). Support: https://ko-fi.com/studio87
