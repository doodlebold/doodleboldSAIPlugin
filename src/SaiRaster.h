#pragma once

// A SAI v1 layer's or mask's pixels: a map of which 32 × 32 tiles hold anything, then, for each tile that does, PackBits
// streams of 1024 bytes. A raster layer has eight per tile, the first four premultiplied B, G, R and A at 8 bits (libsai's
// README). A mask has two, the low and high bytes of a 16-bit coverage that is full at 0x4000: found from libsai's
// 512-red-masked.sai, whose mask so read matches SAI's PNG export of it within one 8-bit step everywhere.
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace sai_plugin {

class VfsFile;

inline constexpr int kTileSide = 32;
inline constexpr std::size_t kTilePixels = kTileSide * kTileSide;

struct Rect {
    int x = 0, y = 0, width = 0, height = 0;
    bool empty() const { return width <= 0 || height <= 0; }
};

// A rectangle of 16-bit values, `channels` to a pixel: straight RGBA (4) or a mask's coverage (1), as the plugin API takes
// them. The rectangle is in the layer's own pixel grid.
struct Plane {
    Rect rect;
    std::size_t channels = 0;
    std::vector<std::uint16_t> values;

    Plane() = default;
    Plane(Rect r, std::size_t c) : rect(r), channels(c), values(std::size_t(r.width) * std::size_t(r.height) * c, 0) {}
    // The pixel at (x, y), which must be inside the rectangle.
    std::uint16_t* at(int x, int y) { return values.data() + index(x, y); }
    const std::uint16_t* at(int x, int y) const { return values.data() + index(x, y); }
    bool contains(int x, int y) const { return x >= rect.x && y >= rect.y && x < rect.x + rect.width && y < rect.y + rect.height; }

private:
    std::size_t index(int x, int y) const { return (std::size_t(y - rect.y) * std::size_t(rect.width) + std::size_t(x - rect.x)) * channels; }
};

// A layer's tile map and tiles, `tilesAcross` × `tilesDown` tiles big, keeping only what falls in `keep`: the smallest
// rectangle round the tiles that hold anything, cut to `keep`, empty when nothing does.
Plane readColourRaster(VfsFile& file, int tilesAcross, int tilesDown, Rect keep);
Plane readMaskRaster(VfsFile& file, int tilesAcross, int tilesDown, Rect keep);

// PackBits, as libsai's samples decode it. Throws CORRUPT when `in` doesn't fill exactly `out`.
void unpackBits(std::span<const std::uint8_t> in, std::span<std::uint8_t> out);

}
