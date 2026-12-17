# PaintTool SAI files for Doodlebold

A [Doodlebold](https://github.com/doodlebold/doodlebold) plugin that opens PaintTool SAI (`.sai`) and SAI2 (`.sai2`) files.

**It never writes SAI files.** It only reads them, so it can't damage one. To keep working on a picture you opened from SAI,
save it in Doodlebold's own format.

## Download

Get the newest version from the [latest release](https://github.com/doodlebold/doodleboldSAIPlugin/releases/latest):

- **Windows:** [`sai.dll`](https://github.com/doodlebold/doodleboldSAIPlugin/releases/latest/download/sai.dll)
- **Linux:** [`sai.so`](https://github.com/doodlebold/doodleboldSAIPlugin/releases/latest/download/sai.so)

## Install

1. In Doodlebold, open **Options › Plugins** and choose **Open Plugins Folder**.
2. Put the file you downloaded in that folder.
3. Restart Doodlebold. It asks once whether to allow the plugin.

Then **File › Open** takes `.sai` and `.sai2` files.

## What opens

Layers and their pixels, folders, layer masks, blend modes, opacity, visibility, clipping, and the paper colour.

A few things can't come across, and Doodlebold shows a note naming each layer concerned:

- linework and text layers open empty, keeping their names and places;
- rulers and grids are left out;
- paper textures, effects and layer locks are dropped.

The full list is in [docs/features.md](docs/features.md).

## More

- [What opens, in full](docs/features.md), with how closely it matches SAI.
- [Building and testing](docs/building.md).
- [How it works](docs/how-it-works.md): how SAI and SAI2 files are read.
- [Releasing](docs/releasing.md): how a new version is built and published.
- [Licences](docs/licences.md).

## Licence

MIT, copyright doodlebold: see [`LICENSE`](LICENSE). The plugin uses code and samples from
[libsai](https://github.com/Wunkolo/libsai) under its MIT licence; see [docs/licences.md](docs/licences.md).
