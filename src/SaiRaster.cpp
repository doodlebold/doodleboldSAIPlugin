#include "SaiRaster.h"

#include "SaiError.h"
#include "SaiNumbers.h"
#include "SaiVfs.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cstring>

namespace sai_plugin {

namespace {

// PackBits: a length byte below this copies (length + 1) bytes; above it repeats the next byte (257 − length) times; this
// value itself does nothing.
constexpr std::uint8_t kPackBitsNoOp = 128;
// A run's length byte is this minus the run's count (libsai's samples decode it as (length ^ 0xFF) + 2).
constexpr std::size_t kPackBitsRunBase = 257;

// The streams of a tile: a raster layer's eight, of which the first four are B, G, R and A; a mask's two, the low and high
// bytes of its coverage.
constexpr int kMostStreams = 8;
struct TileFormat {
    int streams;  // in the file
    int kept;     // decoded; the rest are skipped
};
constexpr TileFormat kColourTiles = {kMostStreams, 4};
constexpr TileFormat kMaskTiles = {2, 2};
enum ColourStream { kBlue = 0, kGreen = 1, kRed = 2, kAlpha = 3 };
enum MaskStream { kLowByte = 0, kHighByte = 1 };

// A mask's coverage where it shows the layer fully, in every mask of libsai's samples (a few pixels there go a little past
// it: they are taken as full).
constexpr std::uint32_t kMaskFull = 0x4000;
constexpr int kBitsPerByte = 8;

using TilePlanes = std::array<std::array<std::uint8_t, kTilePixels>, kMostStreams>;

void premultipliedToStraight(const TilePlanes& tile, std::size_t i, std::uint16_t* out) {
    const std::uint32_t alpha = tile[kAlpha][i];
    if (alpha == 0) {
        std::fill(out, out + kChannels, std::uint16_t{0});
        return;
    }
    const auto straighten = [alpha](std::uint32_t value) {
        return static_cast<std::uint16_t>(std::min(kMax16, (value * kMax16 + alpha / 2) / alpha));
    };
    out[0] = straighten(tile[kRed][i]);
    out[1] = straighten(tile[kGreen][i]);
    out[2] = straighten(tile[kBlue][i]);
    out[kAlphaChannel] = static_cast<std::uint16_t>(alpha * kWiden8To16);
}

void maskToCoverage(const TilePlanes& tile, std::size_t i, std::uint16_t* out) {
    const std::uint32_t value = tile[kLowByte][i] | (std::uint32_t{tile[kHighByte][i]} << kBitsPerByte);
    *out = static_cast<std::uint16_t>(std::min(kMax16, (value * kMax16 + kMaskFull / 2) / kMaskFull));
}

void readTile(VfsFile& file, TileFormat format, TilePlanes& tile) {
    std::array<std::uint8_t, UINT16_MAX> packed;
    for (int stream = 0; stream < format.streams; ++stream) {
        const auto size = file.read<std::uint16_t>();
        if (stream >= format.kept) {
            file.skip(size);
            continue;
        }
        file.read(packed.data(), size);
        unpackBits({packed.data(), size}, tile[std::size_t(stream)]);
    }
}

Rect activeTiles(const std::vector<std::uint8_t>& map, int tilesAcross) {
    int left = INT_MAX, top = INT_MAX, right = -1, bottom = -1;  // in tiles, inclusive
    for (std::size_t i = 0; i < map.size(); ++i) {
        if (!map[i])
            continue;
        const int tx = static_cast<int>(i % std::size_t(tilesAcross)), ty = static_cast<int>(i / std::size_t(tilesAcross));
        left = std::min(left, tx), right = std::max(right, tx);
        top = std::min(top, ty), bottom = std::max(bottom, ty);
    }
    if (right < 0)
        return {};
    return {left * kTileSide, top * kTileSide, (right - left + 1) * kTileSide, (bottom - top + 1) * kTileSide};
}

Rect intersection(Rect a, Rect b) {
    const int x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y);
    const int x1 = std::min(a.x + a.width, b.x + b.width), y1 = std::min(a.y + a.height, b.y + b.height);
    return x1 > x0 && y1 > y0 ? Rect{x0, y0, x1 - x0, y1 - y0} : Rect{};
}

template <typename Convert>
Plane readRaster(VfsFile& file, int tilesAcross, int tilesDown, Rect keep, TileFormat format, std::size_t channels, Convert convert) {
    const std::size_t tileCount = std::size_t(tilesAcross) * std::size_t(tilesDown);
    if (tileCount > file.left())
        fail(DOODLEBOLD_ERROR_CORRUPT, "a layer's tile map is larger than the layer");
    std::vector<std::uint8_t> map(tileCount);
    file.read(map.data(), map.size());

    const Rect area = intersection(activeTiles(map, tilesAcross), keep);
    Plane out = area.empty() ? Plane() : Plane(area, channels);
    TilePlanes tile;
    for (std::size_t i = 0; i < tileCount; ++i) {
        if (!map[i])
            continue;
        readTile(file, format, tile);
        const int tileX = static_cast<int>(i % std::size_t(tilesAcross)) * kTileSide;
        const int tileY = static_cast<int>(i / std::size_t(tilesAcross)) * kTileSide;
        const Rect part = intersection({tileX, tileY, kTileSide, kTileSide}, out.rect);
        for (int y = part.y; y < part.y + part.height; ++y)
            for (int x = part.x; x < part.x + part.width; ++x)
                convert(tile, std::size_t(y - tileY) * kTileSide + std::size_t(x - tileX), out.at(x, y));
    }
    return out;
}

}

void unpackBits(std::span<const std::uint8_t> in, std::span<std::uint8_t> out) {
    std::size_t from = 0, to = 0;
    while (to < out.size()) {
        if (from >= in.size())
            fail(DOODLEBOLD_ERROR_CORRUPT, "a layer's pixels end too soon");
        const std::uint8_t length = in[from++];
        if (length == kPackBitsNoOp)
            continue;
        const bool literal = length < kPackBitsNoOp;
        const std::size_t count = literal ? std::size_t{length} + 1 : kPackBitsRunBase - std::size_t{length};
        if (count > out.size() - to || from + (literal ? count : 1) > in.size())
            fail(DOODLEBOLD_ERROR_CORRUPT, "a layer's pixels don't fit their tile");
        if (literal) {
            std::memcpy(out.data() + to, in.data() + from, count);
            from += count;
        } else {
            std::memset(out.data() + to, in[from++], count);
        }
        to += count;
    }
}

Plane readColourRaster(VfsFile& file, int tilesAcross, int tilesDown, Rect keep) {
    return readRaster(file, tilesAcross, tilesDown, keep, kColourTiles, kChannels, premultipliedToStraight);
}

Plane readMaskRaster(VfsFile& file, int tilesAcross, int tilesDown, Rect keep) {
    return readRaster(file, tilesAcross, tilesDown, keep, kMaskTiles, 1, maskToCoverage);
}

}
