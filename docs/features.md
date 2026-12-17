# What opens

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

## How well it matches

- **SAI v1.** libsai's `gradient-x.sai` and `512-red.sai` open matching SAI's own PNG exports to the bit, and the masked
  sample within one 8-bit step.
- **SAI2.** Every SAI2 sample of Normal layers, composited, matches SAI2's PNG export of it within one 8-bit step: folders,
  masks, paper, opacity, moved and painted layers included.

## Blend modes

Most modes map to Doodlebold's mode of the same name. SAI's Luminosity, Shade and Lumi & Shade (SAI2's Shine, Shade and
Shade/Shine) map to Doodlebold's Brighten, Deepen and Deepen/Brighten. That is by name; it hasn't been compared pixel for
pixel with Doodlebold.

SAI2's eight special modes, which its Options › Preference can add to the list marked "[TS]" (Linear Burn, Linear Dodge, Linear
Light, Color Burn, Color Dodge, Vivid Light, Hard Mix and Difference), map to Doodlebold's modes of those names; its Hard Mix
[TS] and Difference [TS] map to Hard Mix (Shape) and Difference (Shape).
