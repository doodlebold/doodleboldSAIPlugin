#pragma once

// A SAI2 layer's or mask's pixels ("lpix", "mpix"): "dpcm", then the byte count of each row of 32 × 32 tiles, then the rows.
// A row is records, each 0xFF, a kind byte (high nibble the kind, low nibble the tile's column on the canvas, mod 16) and its
// data:
//   0xAx, u16 n: a tile, n bytes of delta bitstream (libsai's UnpackDeltaRLE16 scheme), channel after channel
//   0x0x, u16 n: n + 1 empty tiles
//   0x5x, a u16 for each channel: a tile of one value
//   0xFx: the end of the row
// A tile's value at a pixel is clamp(left + up − up-left, 0, kSai2Full) plus that pixel's delta, from 0 at the tile's edges.
#include "SaiRaster.h"

#include <cstdint>
#include <span>
#include <vector>

namespace sai_plugin {

// Decodes `channels` channels of `count` deltas each from a tile's bitstream, into `out` (interleaved: value i of channel c
// at i * channels + c). Throws CORRUPT unless the bitstream holds them.
void unpackDeltas(std::span<const std::uint8_t> in, int channels, std::size_t count, std::span<std::int16_t> out);

// The pixels of a part laid out in `tiles` (in tiles on the canvas), as stored: `channels` values of 0 to kSai2Full a pixel,
// cut to the canvas `canvasWidth` × `canvasHeight`. Empty when nothing is in it.
struct StoredPlane {
    Rect rect;  // on the canvas, in pixels
    int channels = 0;
    std::vector<std::uint16_t> values;
};
StoredPlane readSai2Tiles(std::span<const std::uint8_t> part, Rect tiles, int channels, int canvasWidth, int canvasHeight);


}
