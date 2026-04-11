# mostafa-the-game

Linux SDL3 port of the game using repository-local dependency trees.

## Overview

- Runtime: SDL3 + SDL3_ttf
- Platform target: Linux only
- Build system: top-level CMake
- Dependencies: built from local `SDL/` and `SDL_ttf/` folders

## Prerequisites

- Linux toolchain with a C11-capable compiler
- CMake 3.22+
- Ninja (recommended generator)

The project links SDL and SDL_ttf from this repository, but system graphics/audio/font dependencies required by SDL may still be needed on your distro.

## Build Presets (Recommended)

Release presets are provided for both compilers and both optimization profiles:

- `clang-portable`: Clang, portable Release defaults
- `clang-max-native`: Clang, aggressive native tuning
- `gcc-portable`: GCC, portable Release defaults
- `gcc-max-native`: GCC, aggressive native tuning

Examples:

```bash
cmake --preset clang-portable
cmake --build --preset build-clang-portable

cmake --preset gcc-max-native
cmake --build --preset build-gcc-max-native
```

## Build (Debug)

```bash
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug -j
```

## Build (Release, optimized)

```bash
cmake -S . -B build-release -G Ninja \
	-DCMAKE_BUILD_TYPE=Release \
	-DMTG_ENABLE_LTO=ON \
	-DMTG_OPT_PROFILE=portable

cmake --build build-release -j
```

For maximum machine-specific performance:

```bash
cmake -S . -B build-release-native -G Ninja \
	-DCMAKE_BUILD_TYPE=Release \
	-DMTG_ENABLE_LTO=ON \
	-DMTG_OPT_PROFILE=max-native

cmake --build build-release-native -j
```

## Run

Run from the build directory so relative asset paths resolve correctly.

```bash
cd build-debug
./mostafa-the-game
```

Or for release:

```bash
cd build-release
./mostafa-the-game
```

## Controls

Keyboard mappings are documented in [docs/CONTROLS.md](docs/CONTROLS.md).

## CMake Options

- `MTG_ENABLE_LTO` (default `ON`): Enable link-time optimization for Release.
- `MTG_ENABLE_NATIVE` (default `OFF`): Enable `-march=native` in Release.
- `MTG_ENABLE_FAST_MATH` (default `OFF`): Enable `-ffast-math` in Release.
- `MTG_OPT_PROFILE` (default `portable`):
  - `portable`: Keep Release defaults portable across machines.
  - `max-native`: Aggressive native profile, implying `-march=native` and `-ffast-math`.

## Assets

Bitmap assets from `bin/` are copied to the executable output directory by a post-build step. If assets appear missing at runtime, rebuild and run from the matching build folder.

## Font Notes

Text rendering uses SDL_ttf with fallback Linux font paths. You can override the selected font file with:

```bash
MTG_FONT_PATH=/absolute/path/to/font.ttf ./mostafa-the-game
```

## Troubleshooting

- `libdecor-gtk` warnings on Wayland are non-fatal in many environments.
- If startup aborts immediately, verify you launched from `build-debug/` or `build-release/` so `./*.bmp` files are found.
- If specific glyphs are missing, set `MTG_FONT_PATH` to a font with the required script coverage.
