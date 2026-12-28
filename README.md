# Marleyverse-001

A six-operator FM synthesizer (VST3, AU, standalone) that recreates the Yamaha DX7, with a dreamcore interface
and a chord section inspired by the Orchid ORC-N20. It comes with 32 original voices, and
`.syx` banks and single voices can be loaded.

## Download

Windows (64-bit) and Mac (Apple Silicon and Intel): see [Releases](https://github.com/Limarley/Marleyverse-001/releases/latest).
Installation steps, in Portuguese, are in [install](install) and in each zip.

## Build on macOS

Needs the Xcode Command Line Tools, CMake and Ninja. JUCE 9.0.7 is downloaded during configuration.

    python3 -m venv .tools && .tools/bin/pip install cmake ninja
    PATH="$PWD/.tools/bin:$PATH" cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    PATH="$PWD/.tools/bin:$PATH" cmake --build build

The plug-ins are written to `build/Marleyverse001_artefacts/Release`.

## Tests

- `test/selftest.cpp`: engine only (tuning, envelope rates, levels, LFO, sysex, stability).
- `test/check.cpp`: whole plug-in and interface snapshots (`-DMV_BUILD_CHECK=ON`).
- `test/compare.cpp`: engine against the VDX7 emulator, needs that emulator and the DX7 cartridge voices, neither of which is included.

## Licence and credits

AGPL-3.0 (see `LICENSE`). JUCE is used under the AGPLv3. The algorithm table, output filter coefficients and
envelope delay behaviour follow VDX7 (GPLv3). Other sources: ajxs's DX7 ROM disassembly, Ken Shirriff's
reverse engineering of the DX7 chips (righto.com), Google's music-synthesizer-for-android, and Dexed.
Fonts: VT323, Poppins and Press Start 2P (SIL Open Font License, texts in `Assets/licenses`).
DX7 and Yamaha are trademarks of Yamaha Corporation, and Orchid is a trademark of its owner; neither is
affiliated with this project.
