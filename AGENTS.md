# AGENTS.md

Guidance for OpenCode sessions working in this repo. A JUCE 8 audio plugin
(spectral pitch quantizer — VST3 / Standalone / AU), CMake build, Windows-first.

## Toolchain (Windows)
- Compiler: MSVC via **Visual Studio Build Tools 18** (already installed).
- **CMake is NOT on PATH.** Use the one bundled with VS:
  `C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`
- JUCE is a git submodule pinned to tag **8.0.14** at `third_party/JUCE`. After a fresh clone run `git submodule update --init --recursive` (configure will fail otherwise).

## Commands
```powershell
$cmake = "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
# configure (once)
& $cmake -B build -G "Visual Studio 18 2026" -A x64
# build (a format target rebuilds SharedCode automatically)
& $cmake --build build --config Release --target PitchQuantizer_VST3
& $cmake --build build --config Release --target PitchQuantizer_Standalone
```
- **There is no test suite, lint, or typecheck.** "Verification" = it builds; then load the plugin in a host.
- Each Bash tool call is a **fresh PowerShell process** — `$cmake` does not persist between calls, so redefine it inline in every command.
- Build **`PitchQuantizer_VST3`** to verify in a host. The DAW loads the symlinked VST3, so building only `_Standalone` changes nothing the host sees.
- `JUCE_VST3_COPY_DIR` override and `COPY_PLUGIN_AFTER_BUILD` are intentionally **off** (see deploy note below). Do not turn auto-copy back on.

## Build gotchas (do not relearn these the hard way)
- **Do NOT re-enable LTO** (`juce_recommended_lto_flags`). MSVC hits recurring `C1001` internal compiler errors in JUCE's harfbuzz/SheenBidi headers under `/GL`. It was removed deliberately. If you see a `C1001` in a JUCE header, it's usually a transient/flaky ICE — just rebuild the same target again. The same "just rebuild" applies to `D8040` (child-process spawn failure).
- **Unload the plugin from any host before rebuilding.** The system VST3 is a *symlink* to `build/.../VST3/CHROMlArp.vst3`, so a host that has it loaded locks the build output → `LNK1104: cannot open file ...CHROMlArp.vst3`. Close the DAW / remove the plugin, then rebuild. (Renaming `PRODUCT_NAME` changes the artefact filename, so an old instance locked on the previous name won't block the new build.)

## VST3 deploy (symlink, not copy)
- `C:\Program Files\Common Files\VST3\CHROMlArp.vst3` is a **directory symlink** → `build/PitchQuantizer_artefacts/Release/VST3/CHROMlArp.vst3`. Rebuilds auto-propagate; DAWs scan it from the system folder.
- The CMake **target/project is still `PitchQuantizer`** (build commands unchanged), but `PRODUCT_NAME` is `CHROMlArp` — that drives the `.vst3` artefact filename and the host-visible plugin name. `COMPANY_NAME` is `AfkaraLP`; email is intentionally unset (JUCE has no field for it).
- Creating/removing the symlink needs admin (UAC). This shell is **not** elevated — use `Start-Process -Verb RunAs` for any operation under `C:\Program Files\`. Remove a dir-symlink with `rmdir` (not `del`, which follows the link into the target).
- If `build/` is wiped (or you change `PRODUCT_NAME`), recreate the link (elevated):
  `mklink /D "C:\Program Files\Common Files\VST3\CHROMlArp.vst3" "<repo>\build\PitchQuantizer_artefacts\Release\VST3\CHROMlArp.vst3"`
- **VST3 sub-category:** set via the `VST3_CATEGORIES` arg to `juce_add_plugin` (multi-value; JUCE pipe-joins entries). Quote tokens that contain spaces — `VST3_CATEGORIES Fx "Pitch Shift"` — or CMake splits `"Pitch Shift"` into two separate categories.
- Changing `PRODUCT_NAME` changes the VST3 UID, so hosts treat it as a **new plugin** (old project instances show as missing) and they cache the prior name/category. Force a rescan after a rename or category change — FL Studio: *Options ▸ Manage plugins ▸ tick "Rescan already verified plugins" ▸ Find more plugins*.

## JUCE 8 API quirks (this repo, verified)
- **Fonts:** construct via `juce::Font(juce::FontOptions(...))`, not the deprecated `Font(float, styleFlags)`.
- **Range skew:** use the constructor `NormalisableRange<float>(min, max, interval, skewFactor)`. `withSkewForCentre()` does **not** exist in this JUCE 8.
- **No modal loops** (`JUCE_MODAL_LOOPS_PERMITTED=0`): `PopupMenu::show()` / `showMenu()` are `#if`'d out. Use `showMenuAsync(Options{}, [](int){...})` with a `Component::SafePointer` for `this`.
- **Non-ASCII in strings:** build codepoints explicitly, e.g. `juce::String::charToString((juce::juce_wchar)0x25BE)` — `\xHH` escapes in literals mojibake.
- **FFT normalization:** `juce::dsp::FFT::perform` inverse convention is handled by self-calibration in `SpectralEngine` (don't assume a specific 1/N scaling).

## Architecture
- `Source/PluginProcessor.{h,cpp}` — `AudioProcessor` + **APVTS**. `createLayout()` is the single source of truth for parameters: `strength, threshold, mix, output, lowcut, highcut, fftsize, overlap, root, note0..note11`. `processBlock` reads params and feeds `SpectralEngine`.
- `Source/SpectralEngine.{h,cpp}` — DSP. `ScaleMapper` classifies each bin in-key/out-of-key within the low/high band limits. `STFTChannel` does Hann-windowed overlap-add FFT/IFFT; per frame it **attenuates out-of-key bins by `strength` and leaves in-key bins untouched — energy is removed, never redistributed or boosted** (deliberate design decision; do not re-add summation into in-key bins). `calibrate()` self-measures the windowing/overlap gain. **All DSP changes go here.**
- `Source/PluginEditor.{h,cpp}` — editor, custom neobrutalist `SpectralLNF`, `SpectrumPanel`, `PianoNoteSelector`. Scale-preset buttons open an async root `PopupMenu`; pitch classes are toggled by clicking piano keys (bound to `note0..11` params).

## Conventions
- Comments: existing code uses sparse section separators only; don't add explanatory comments.
- `PLUGIN_MANUFACTURER_CODE`/`PLUGIN_CODE` must stay 4 uppercase chars and differ from each other.
