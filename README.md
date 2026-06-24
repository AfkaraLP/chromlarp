# CHROMlArp

A spectral pitch quantizer plugin by **AfkaraLP**, built with JUCE 8.

CHROMlArp works in the frequency domain: it attenuates FFT bins that land on
out-of-key semitones (within a configurable band) while leaving in-key content
untouched — so out-of-key pitches are filtered away **without boosting** the
rest of the signal.

![CHROMlArp plugin UI](images/screenshot.png)

## Features
- Real-time spectrum display with the active band and selected scale overlaid
- Clickable piano keyboard to toggle the 12 pitch classes and set the root
- Scale presets: Major, Minor, Harmonic minor, Maj/Min Pentatonic, Blues, Dorian, Chromatic, None
- Strength, threshold, mix, output, low/high cut, FFT size and overlap
- **VST3** / AU / Standalone · Category: *Fx ▸ Pitch Shift*

## Install
Grab the latest `CHROMlArp-<OS>-VST3.zip` from [Releases](../../releases), unzip, and place `CHROMlArp.vst3` in:
- **Windows** — `C:\Program Files\Common Files\VST3\`
- **macOS** — `~/Library/Audio/Plug-Ins/VST3/` *(unsigned build — run `xattr -cr` on it if macOS blocks it on first load)*

## Build
Needs CMake ≥ 3.22 and a C++17 compiler. JUCE is a git submodule.

```bash
git clone --recurse-submodules https://github.com/AfkaraLP/chromlarp.git
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target PitchQuantizer_VST3
```

See [`AGENTS.md`](AGENTS.md) for Windows/toolchain details.

---

_Built with GLM-5.2._
