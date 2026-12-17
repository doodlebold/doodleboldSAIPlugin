# How it works

The readers are this repository's own code. They were written from [libsai](https://github.com/Wunkolo/libsai)'s documentation
and source, from libsai's SAI v1 sample files, and from SAI2 files made for this in SAI2 itself. The plugin doesn't link libsai;
the tests use it as an independent check.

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
