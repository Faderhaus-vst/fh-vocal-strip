# FH Vocal Strip

A complete vocal chain in one plugin, by Faderhaus. VST3 for Windows, built with JUCE.

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/Z6C22C3YPM)

![FH Vocal Strip](docs/screenshot.png)

Eleven modules in a fixed order. Every module is the actual Faderhaus plugin, embedded with its own editor: click a tile
to open that plugin below the chain. Presets load the whole chain at once and are grouped by direction
(Rap / Trap, Pop / R&B, Rock / Live band, Podcast / Speech).

| Module | Plugin |
|---|---|
| Vocal Denoise | FH Vocal Denoise |
| Vocal Gate | FH Vocal Gate |
| Tune | FH Tune |
| EQ 2 | FH EQ 2 |
| De-Esser | FH De-Esser |
| Vocal Compressor | FH Vocal Compressor |
| Saturation 2 | FH Saturation 2 |
| Ensemble | FH Ensemble |
| Delay 2 | FH Delay 2 |
| Reverb 2 | FH Reverb 2 |
| Vocal Limiter | FH Vocal Limiter |

## Live | Recording

One switch sets every module to low latency for tracking or to its best quality for mixing. The preset stays as it
is; the switch is saved with the project. The total latency is shown and reported to the host.

| Module | Live | Recording |
|---|---|---|
| Vocal Denoise | Quality Live (FFT 256 at 48 kHz) | Quality High (FFT 1024) |
| Vocal Gate | Lookahead off | Lookahead 1.5 ms |
| Tune | Mode Live (20 ms) | Mode Quality (40 ms) |
| EQ 2 | Phase Zero Latency | Phase Linear, quality Medium |
| De-Esser | Lookahead 0 ms | Lookahead 3 ms |
| Saturation 2 | Oversampling off | Oversampling 2x |
| Vocal Limiter | Lookahead 0.1 ms | Lookahead 3 ms |

## Build

Requirements: Windows, Visual Studio 2022 (C++ desktop workload), CMake 3.22 or newer, Python 3.

```powershell
git clone --recursive https://github.com/Faderhaus-vst/fh-vocal-strip.git
cd fh-vocal-strip
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
build\FhVocalStripTest_artefacts\Release\FhVocalStripTest.exe
```

The plugin ends up in `build\FhVocalStrip_artefacts\Release\VST3\FH Vocal Strip.vst3` (it is not installed
automatically). JUCE is a submodule in `libs/JUCE`; if you cloned without `--recursive`, run
`git submodule update --init`.

## How the modules get in

The strip is a bundle: `tools/import_modules.py` runs while CMake configures and copies the source code of the eleven
module plugins into the build folder (`build/pbv/Modules/<id>`), each file wrapped in its own namespace so that classes
with the same name in different plugins do not collide. Only mechanical changes are made (the plugin factory and the
string table get bundle names); the behaviour of each plugin stays exactly as in its own repository.

The module sources are searched in this order:

1. the folder in the environment variable `FH_MODULES_DIR` (one sub-folder per module),
2. `modules/<name>/` in this repository - copies of the module plugins, so a fresh clone builds on its own,
3. the development folders next to this repository.

`tools/vendor_modules.py` refreshes `modules/` from the module repositories: it copies exactly what the import reads
(`CMakeLists.txt` and the source files), nothing else.

## Layout

- `Source/Engine/Embedded.*` embeds a complete plugin (any `juce::AudioProcessor`), `Chain.*` is the chain with latency
  sum and bypass crossfades (switched-off modules keep running, the dry signal is delayed by their latency, so the
  latency does not change when a module is switched on or off), `Params.*` links the host parameters
  `<module>_<param>` to the plugins, `Modules.cpp` defines what Live | Recording changes per module.
- `Source/Plugin.cpp` (processor), `Presets.cpp` (factory presets), `Strings.cpp` (English and German),
  `Ui/StripView.cpp` (editor).
- `kit/` and `design/`: shared plugin framework and design system of the Faderhaus plugins (copies).
- `Tests/VocalStripTest.cpp`: measurement test of the whole strip.

## License

FH Vocal Strip is free software under the GNU Affero General Public License v3.0, see [LICENSE](LICENSE).
JUCE is used under the terms of its own license (AGPLv3 option).
