# SAI2 sample files

Made on 2026-12-07 with PaintTool SAI Ver.2 (64bit) Preview.2026.07.02b, each beside SAI2's own PNG export of it. They hold
only simple test shapes: a red square (255, 0, 0) at (32, 32)–(95, 95) on a 256 × 256 canvas and, in the two-layer files, a blue
square (0, 0, 255) at (64, 64)–(159, 159) above it. Each file differs from `base.sai2` or `two-layers.sai2` by one thing, set in
SAI2:

| File | The one difference |
|---|---|
| `base.sai2` | one layer "Layer1" with the red square |
| `empty.sai2` | the layer cleared |
| `alpha.sai2` | the square at alpha 128 |
| `moved.sai2` | the square moved 64 px left, half off the canvas |
| `large.sai2`, `odd-size.sai2` | the base on a 1024 × 768 and a 250 × 190 canvas |
| `white.sai2`, `black.sai2`, `color-bg.sai2` | white, black and colour (SAI2's default grey) paper |
| `transparent-white.sai2` | transparent, shown over white (no PNG export) |
| `two-layers.sai2` | "Layer2" with the blue square added |
| `opacity.sai2` | two-layers, Layer1 at 50 % |
| `hidden.sai2` | two-layers, Layer2 hidden |
| `clipped.sai2` | two-layers, Layer2 clipped to Layer1 |
| `name.sai2` | two-layers, Layer1 renamed "線画 Test" |
| `folder.sai2`, `folder-pass.sai2` | two-layers, Layer2 in "Folder1", Normal and Pass |
| `blend-*.sai2` | two-layers, Layer2 in each of SAI2's blend modes |
| `blend-linear-burn.sai2` … `blend-difference-ts.sai2` | two-layers, Layer2 in each of SAI2's eight "[TS]" modes, listed only with Options › Preference › "Add 'The 8 Special Blending Modes'…" on (made 2026-12-17) |
| `mask.sai2`, `mask-off.sai2` | the base with a mask hiding x < 64, on and off |
| `nested-folders.sai2` | folder: Layer2 in "Folder2" in "Folder1" |
| `folder-opacity.sai2`, `folder-hidden.sai2` | nested-folders, Folder1 at 50 %, and hidden |
| `text.sai2` | the base with a text layer "Hello" |
| `linework.sai2` | the base with a linework layer holding one stroke |
| `lock-alpha.sai2`, `lock-pixels.sai2`, `lock-move.sai2`, `lock-all.sai2` | the base with one of the four Lock buttons on (no PNG exports) |
| `selection-source.sai2` | the base with Layer1 marked "Selection Source" (no PNG export) |
| `paper-texture.sai2` | the base with the "Canvas" paper texture |
| `effect-fringe.sai2`, `effect-binary.sai2` | the base with the Water Fringe and the Binary Color effect |
| `ruler-perspective.sai2`, `ruler-grid.sai2`, `ruler-symmetric.sai2` | the base with a 1-point perspective ruler, a 2-point perspective grid, and a symmetric ruler |
| `floating.sai2` | the base with part of the square selected, cut and moved with the Move tool, saved while still floating |
| `brush-stroke.sai2` | the base with a soft brush stroke painted on Layer1 |
| `copied-layers.sai2` | alpha, Layer1 renamed "Folder1" and copied twice with Layer › Copy Layer, then a new empty "Layer1" copied once (made 2026-12-17) |
| `new-canvas.sai2` | a 600 × 600 canvas at 350 ppi made with File › New (white paper, which brings a `thum` part), with brush strokes |
