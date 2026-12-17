# PaintTool SAI files for Doodlebold

A [Doodlebold](https://github.com/doodlebold/doodlebold) file-format plugin that opens PaintTool SAI v1 files (`.sai`) and SAI2
files (`.sai2`).

**It never writes SAI files.** It only reads them, so it can't damage one. To keep working on a picture you opened from SAI,
save it in Doodlebold's own format.

Its readers are this repository's own code. They were written from [libsai](https://github.com/Wunkolo/libsai)'s documentation
and source, from libsai's SAI v1 sample files, and from SAI2 files made for this in SAI2 itself. The plugin doesn't link libsai;
the tests use it as an independent check.

## What opens

Doodlebold shows a note when a file opens with something left out or changed, and names the layers it concerns.

| Feature | SAI v1 (`.sai`) | SAI2 (`.sai2`) |
|---|---|---|
| Raster layers | Yes | Yes |
| Pixels | Yes. 8 bits a channel, widened to 16 | Yes. SAI2's 0–0x4000 steps, widened to 16 |
| Semi-transparent pixels | Yes | Yes |
| Layer names | Yes. Names that aren't UTF-8 show non-ASCII letters as `?`, with a note | Yes (UTF-16, with SAI2's number, as "Layer1", and a copy's in brackets, as "Layer1(2)") |
| Opacity | Yes | Yes |
| Visibility | Yes | Yes |
| Clipping | Yes | Yes |
| Blend modes | Yes; Binary Color opens as Normal, with a note | Yes, all 26 of SAI2 2026.07.02b's, and its eight special "[TS]" modes |
| Folders, nested | Yes | Yes, with their opacity, visibility and Pass/Normal |
| Layer masks | Yes; whether one is on is read from the mask's own visibility, not yet confirmed by a sample | Yes, on or off |
| Masks on folders | Left out, with a note | Left out, with a note |
| Layers moved off the canvas | The part on the canvas | The part on the canvas |
| Floating selections (cut and moved, not yet dropped) | — | Yes, laid onto their layer as SAI2 shows it |
| Greyscale canvases | — | Refused with a clear message: no sample could be made to check them against |
| Empty layers | Yes | Yes |
| Canvas size and resolution | Yes | Yes |
| Paper colour | No paper in SAI v1: opens transparent | White, black or a colour: opens as the canvas background |
| Linework (vector) layers | Open empty, keeping their name and place, with a note | Same |
| Text layers | — | Open empty, keeping their name and place, with a note (the file keeps no pixels for them) |
| Perspective rulers, grids, symmetric rulers | — | Left out, with a note naming each (drawing guides, no picture) |
| History, colour profile | — | Not picture data: ignored |
| Very large canvases | Yes | Yes (8000 × 6000 checked) |
| Preserve Opacity / locks | Dropped, with a note | Dropped, with a note |
| Selection Source | — | Dropped, with a note |
| Paper textures, Water Fringe, effects | Dropped, with a note | Dropped, with a note |

How well it matches:

- **SAI v1.** libsai's `gradient-x.sai` and `512-red.sai` open matching SAI's own PNG exports to the bit, and the masked
  sample within one 8-bit step.
- **SAI2.** Every SAI2 sample of Normal layers, composited, matches SAI2's PNG export of it within one 8-bit step: folders,
  masks, paper, opacity, moved and painted layers included.

### Blend modes

Most modes map to Doodlebold's mode of the same name. SAI's Luminosity, Shade and Lumi & Shade (SAI2's Shine, Shade and
Shade/Shine) map to Doodlebold's Brighten, Deepen and Deepen/Brighten. That is by name; it hasn't been compared pixel for
pixel with Doodlebold.

SAI2's eight special modes, which its Options › Preference can add to the list marked "[TS]" (Linear Burn, Linear Dodge, Linear
Light, Color Burn, Color Dodge, Vivid Light, Hard Mix and Difference), map to Doodlebold's modes of those names; its Hard Mix
[TS] and Difference [TS] map to Hard Mix (Shape) and Difference (Shape).

## Building

You need CMake 3.21 or later and a C++20 compiler. The tests also need GoogleTest.

```bash
git clone --recursive https://github.com/doodlebold/doodleboldSAIPlugin
```

```bash
cmake -S . -B build
```

```bash
cmake --build build -j8
```

```bash
ctest --test-dir build
```

The plugin is `build/sai.so`. It has been built and tested on Linux only. The build is set up for Windows (`sai.dll`) and macOS
(`sai.dylib`) too, but hasn't been tried there.

- **Linux runtime.** The plugin carries the C++ runtime inside it when the system has its static library (Fedora:
  `libstdc++-static`). Without it, CMake says so and the plugin uses the system's `libstdc++.so` instead. Doodlebold's plugin
  helper has that loaded already, so it works either way. A plugin you hand to others should be built with the static library.
- **Windows runtime.** The build links the runtime statically.
- **The real plugin host.** `-DDOODLEBOLD_SOURCE_DIR=/path/to/doodlebold` also builds `doodlebold-plugin-host` from a
  Doodlebold checkout, without changing it. The tests then run the plugin inside that host, under its seccomp filter and
  memory limit (Linux only).
- **Private samples.** `-DSAI_PLUGIN_PRIVATE_SAMPLES=/path/to/folder` adds tests on `.sai` and `.sai2` files kept out of the
  repository: each must open, each `.sai2` is compared with the flattened picture SAI2 keeps in it, and each is fuzzed.

## Installing

1. In Doodlebold, open **Options › Plugins** and choose **Open Plugins Folder**.
2. Put `sai.so` (or `sai.dll`, or `sai.dylib`) in that folder.
3. Restart Doodlebold.

## How it works

- **Reading from memory.** Doodlebold's plugin helper forbids opening files, so the plugin reads everything from the bytes it
  is given. Every size, offset, page link and chain is checked against the file before it is used.
- **SAI v1.** A file is an encrypted file system of 4096-byte pages (libsai's README). The cipher is written here; only SAI v1's
  key table is copied from libsai, with its origin and licence beside it (`src/SaiKey.cpp`).
  - Layers are tiles of PackBits streams, premultiplied 8-bit BGRA.
  - Masks are two streams a tile holding a coverage that is full at 0x4000. That was worked out from libsai's
    `512-red-masked.sai`, and matches SAI's export of it within one 8-bit step.
- **SAI2.** A header, a table of parts, and the parts:
  - **Each layer's description (`layr`).** Listed top to bottom, each folder before what it holds, with:
    - its kind, id, name and name number;
    - bounds in 32-pixel tiles;
    - blend mode, opacity, depth, locks, visibility and clipping;
    - tags for its mask, paper texture and effects.
  - **Pixels (`lpix`) and masks (`mpix`).** Rows of 32 × 32 tiles. Each tile is empty, one value, or a bitstream of deltas
    from a clamped left/up/up-left prediction, in premultiplied B, G, R, A of 0–0x4000.
  - **How the fields were learned.** libsai's `sai2.hpp` gave the container, its decoder the bitstream, and files SAI2 saved
    with one setting changed at a time gave the fields. The code lists what each field holds (`src/Sai2Format.h`,
    `src/Sai2Tiles.h`).
- **No shared state.** Nothing is kept between calls or in globals, so Doodlebold may call the plugin from several threads at
  once. The tests check this under ThreadSanitizer.
- **The plugin API header.** `include/doodlebold/format_plugin.h` is a copy of Doodlebold's
  `plugins/include/doodlebold/format_plugin.h` at `dev` commit `f1ad3b5beca9beec6feb47c8d3c79d3115fe5f58` (2026-12-16), the
  version with the plugin's description, source link and filters. It was copied, not pointed to, so this repository builds
  without a Doodlebold checkout. The header is a versioned C interface (`DOODLEBOLD_PLUGIN_API_VERSION` 1), so a copy stays valid
  until that version changes.

## Licences

- **This plugin.** MIT, copyright doodlebold: see `LICENSE`.
- **libsai.** MIT, copyright Wunkolo; see `third_party/libsai/LICENSE`. It is a git submodule at commit
  `f07ee8878e184eeeded79a5a2ef808bc51a3a7f7` (2026-09-13). The plugin holds a copy of SAI v1's key table from it
  (`src/SaiKey.cpp`, with the licence). The tests build libsai to check the plugin against it.
- **SAI v1 test fixtures.** `tests/fixtures/libsai-samples/` comes from libsai's `sample-files` branch, commit
  `687bdaa4c1ce0b5f37c5758ed89d9e60321d923d`, under libsai's MIT licence: files made in SAI 1.1.0 and SAI's PNG exports of them.
- **SAI2 test fixtures.** `tests/fixtures/sai2-lab/` was made for these tests in PaintTool SAI Ver.2 Preview.2026.07.02b: simple
  shapes only, each beside SAI2's PNG export. Its README lists what each file has.
- **The plugin API header.** From Doodlebold, MIT, copyright doodlebold.
- **stb_image.** Used by the tests only, to read the PNGs; it comes from libsai's `samples/` folder. Public domain or MIT.
