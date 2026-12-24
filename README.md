# FRAGMENTS X

Sample-free procedural percussion synthesizer. C++20, JUCE 9, CMake. **This branch contains new code that has not been compiled yet; use `main` for the last tested version.**
Phases 1 to 5 are tested. Phases 6 to 8 are written here.
What works, what is partial and what is not started: `Docs/STATUS.md`. How it fits together: `Docs/ARCHITECTURE.md`.

## Build

You need CMake 3.22+, a C++20 compiler (Xcode 14+, Visual Studio 2022, or GCC 12+/Clang 15+) and Git. JUCE 9.0.7 is downloaded automatically.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release
    ctest --test-dir build -C Release --output-on-failure

Plug-ins land in `build/FragmentsX_artefacts/Release`. To install, copy:

| System  | VST3 | AU |
|---------|------|----|
| macOS   | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |
| Windows | `C:\Program Files\Common Files\VST3` | |
| Linux   | `~/.vst3` | |

macOS universal binary: add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`.
Linux packages: see `.github/workflows/build.yml`. `-DFX_LINUX_MINIMAL=ON` builds without the ALSA and X11 extension headers, but then the Standalone app has no audio output.

**No toolchain?** On GitHub open Actions, choose `build` and press **Run workflow**. It builds and tests macOS, Windows and Linux and attaches the plug-ins to the run. It never starts by itself.

## Useful options and tools

- `-DFX_BUILD_PLUGIN=OFF` builds only the DSP core, tests and renderer (no JUCE).
- `-DFX_JUCE_PATH=/path/to/JUCE` uses an existing checkout.
- `fragments_render list`, `fragments_render rhythms`, `fragments_render sound "Micro Shards" 12 out.wav "Woven Threes" [song]`, `fragments_render bench`.

## Before you release

- JUCE is dual-licensed: AGPLv3 or a commercial JUCE licence. A closed-source product needs the commercial one.
- Set your own `COMPANY_NAME`, `BUNDLE_ID` and four-character codes in `CMakeLists.txt`, then never change them.
- "Fragments" is the name of a Native Instruments product. Have the name cleared before publishing.
- macOS builds must be signed and notarised to open on other people's machines.
