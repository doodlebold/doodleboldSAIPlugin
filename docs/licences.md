# Licences

- **This plugin.** MIT, copyright doodlebold: see [`LICENSE`](../LICENSE).
- **libsai.** MIT, copyright Wunkolo; see `third_party/libsai/LICENSE`. It is a git submodule at commit
  `f07ee8878e184eeeded79a5a2ef808bc51a3a7f7` (2026-09-13). The plugin holds a copy of SAI v1's key table from it
  (`src/SaiKey.cpp`, with the licence). The tests build libsai to check the plugin against it.
- **SAI v1 test fixtures.** `tests/fixtures/libsai-samples/` comes from libsai's `sample-files` branch, commit
  `687bdaa4c1ce0b5f37c5758ed89d9e60321d923d`, under libsai's MIT licence: files made in SAI 1.1.0 and SAI's PNG exports of them.
- **SAI2 test fixtures.** `tests/fixtures/sai2-lab/` was made for these tests in PaintTool SAI Ver.2 Preview.2026.07.02b: simple
  shapes only, each beside SAI2's PNG export. Its README lists what each file has.
- **The plugin API header.** From Doodlebold, MIT, copyright doodlebold.
- **stb_image.** Used by the tests only, to read the PNGs; it comes from libsai's `samples/` folder. Public domain or MIT.
