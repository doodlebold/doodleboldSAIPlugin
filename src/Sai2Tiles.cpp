#include "Sai2Tiles.h"

#include "Sai2Format.h"
#include "SaiError.h"
#include "SaiNumbers.h"

#include <algorithm>
#include <bit>
#include <cstring>

namespace sai_plugin {

namespace {

[[noreturn]] void corrupt(const char* what) {
    fail(DOODLEBOLD_ERROR_CORRUPT, what);
}

// The bitstream: read from its lowest bit up, a 32-bit little-endian word at a time, which is the same as byte by byte.
class BitReader {
public:
    explicit BitReader(std::span<const std::uint8_t> in) : m_in(in) {}

    // The next bits, at least the longest code's worth while the input lasts, lowest first; beyond its end they are 0.
    std::uint64_t peek() {
        while (m_bits <= kRefillBelow && m_at < m_in.size()) {
            m_buffer |= std::uint64_t{m_in[m_at++]} << m_bits;
            m_bits += kBitsPerByte;
        }
        return m_buffer;
    }
    void skip(int count) {
        if (count > m_bits)
            corrupt("a tile's pixels end too soon");
        m_buffer >>= count;
        m_bits -= count;
    }

private:
    static constexpr int kBitsPerByte = 8;
    // Refilled while it holds this many bits or fewer: enough for the longest code (9 bits of opcode, 15 of value).
    static constexpr int kRefillBelow = 56;

    std::span<const std::uint8_t> m_in;
    std::size_t m_at = 0;
    std::uint64_t m_buffer = 0;
    int m_bits = 0;
};

// The bitstream's codes: an opcode in unary (as many 0 bits as half the opcode, then a 1) and one more bit for its parity.
// Opcode 0 is a 0; 1 to 14 is a value whose magnitude takes that many bits and whose sign the bit above them gives; 15 is a
// run of zeros, as long as kRunBase plus the next kRunBits bits.
constexpr int kOpcodeZero = 0;
constexpr int kOpcodeRun = 15;
constexpr int kLongestUnary = kOpcodeRun / 2;
constexpr int kRunBits = 7;
constexpr std::size_t kRunBase = 8;

std::int16_t signedValue(std::uint64_t bits, int opcode) {
    const std::uint64_t top = std::uint64_t{1} << opcode;
    const auto magnitude = static_cast<std::int32_t>((top | (bits & (top - 1))) - 1);
    return static_cast<std::int16_t>((bits & top) ? -magnitude : magnitude);
}

void unpackChannel(BitReader& bits, int channel, int channels, std::size_t count, std::span<std::int16_t> out) {
    for (std::size_t n = 0; n < count;) {
        const std::uint64_t buffer = bits.peek();
        const int unary = std::countr_zero(buffer);
        if (buffer == 0 || unary > kLongestUnary)
            corrupt("a tile's pixels hold a code that doesn't exist");
        const int opcode = 2 * unary | static_cast<int>((buffer >> (unary + 1)) & 1);
        bits.skip(unary + 2);
        if (opcode == kOpcodeZero || opcode == kOpcodeRun) {
            std::size_t zeros = 1;
            if (opcode == kOpcodeRun) {
                zeros = kRunBase + (bits.peek() & ((1u << kRunBits) - 1));
                bits.skip(kRunBits);
            }
            if (zeros > count - n)
                corrupt("a tile holds more pixels than it has");
            for (std::size_t z = 0; z < zeros; ++z)
                out[(n + z) * std::size_t(channels) + std::size_t(channel)] = 0;
            n += zeros;
            continue;
        }
        const std::int16_t value = signedValue(bits.peek(), opcode);
        bits.skip(opcode + 1);
        out[n++ * std::size_t(channels) + std::size_t(channel)] = value;
    }
}

// The tile's values from its deltas: each the clamped prediction from left, up and up-left, plus its delta.
void rebuildTile(std::span<const std::int16_t> deltas, int channels, std::span<std::uint16_t> out) {
    for (int c = 0; c < channels; ++c) {
        std::uint16_t up[kTileSide] = {};
        for (int y = 0; y < kTileSide; ++y) {
            std::uint16_t left = 0, upLeft = 0;
            for (int x = 0; x < kTileSide; ++x) {
                const std::size_t i = (std::size_t(y) * kTileSide + std::size_t(x)) * std::size_t(channels) + std::size_t(c);
                const std::int32_t predicted = std::clamp<std::int32_t>(std::uint16_t(left + up[x]) - upLeft, 0, kSai2Full);
                upLeft = up[x];
                left = static_cast<std::uint16_t>(predicted + deltas[i]);
                up[x] = left;
                out[i] = left;
            }
        }
    }
}

// The kinds of record in a row of tiles.
constexpr std::uint8_t kRecordMarker = 0xFF;
constexpr std::uint8_t kKindEmpty = 0x0;
constexpr std::uint8_t kKindConstant = 0x5;
constexpr std::uint8_t kKindTile = 0xA;
constexpr std::uint8_t kKindEnd = 0xF;
constexpr int kKindShift = 4;
constexpr std::uint8_t kColumnMask = 0x0F;
constexpr std::size_t kColumnWrap = 16;

constexpr char kTilesMagic[4] = {'d', 'p', 'c', 'm'};

class RowReader {
public:
    RowReader(std::span<const std::uint8_t> row) : m_row(row) {}
    bool done() const { return m_at >= m_row.size(); }
    std::uint8_t byte() {
        need(1);
        return m_row[m_at++];
    }
    std::uint16_t word() {
        need(sizeof(std::uint16_t));
        std::uint16_t v;
        std::memcpy(&v, m_row.data() + m_at, sizeof v);
        m_at += sizeof v;
        return v;
    }
    std::span<const std::uint8_t> bytes(std::size_t n) {
        need(n);
        const auto out = m_row.subspan(m_at, n);
        m_at += n;
        return out;
    }

private:
    void need(std::size_t n) const {
        if (n > m_row.size() - m_at)
            corrupt("a row of tiles ends too soon");
    }
    std::span<const std::uint8_t> m_row;
    std::size_t m_at = 0;
};

// Puts a decoded tile (column tx, row ty on the canvas, in tiles) into `plane`, cut to it.
void placeTile(std::span<const std::uint16_t> tile, int tx, int ty, StoredPlane& plane) {
    const Rect& r = plane.rect;
    for (int y = 0; y < kTileSide; ++y) {
        const std::int64_t py = std::int64_t{ty} * kTileSide + y;
        if (py < r.y || py >= std::int64_t{r.y} + r.height)
            continue;
        for (int x = 0; x < kTileSide; ++x) {
            const std::int64_t px = std::int64_t{tx} * kTileSide + x;
            if (px < r.x || px >= std::int64_t{r.x} + r.width)
                continue;
            std::memcpy(&plane.values[((std::size_t(py - r.y) * std::size_t(r.width)) + std::size_t(px - r.x)) * std::size_t(plane.channels)],
                        &tile[(std::size_t(y) * kTileSide + std::size_t(x)) * std::size_t(plane.channels)],
                        std::size_t(plane.channels) * sizeof(std::uint16_t));
        }
    }
}

void readRow(RowReader row, int tx, int ty, int lastColumn, StoredPlane& plane) {
    if (plane.channels < 1 || std::size_t(plane.channels) > kChannels)
        corrupt("a layer has a number of channels this plugin doesn't know");
    const std::size_t tileValues = kTilePixels * std::size_t(plane.channels);
    std::vector<std::int16_t> deltas(tileValues);
    std::vector<std::uint16_t> tile(tileValues);
    for (;;) {
        if (row.byte() != kRecordMarker)
            corrupt("a row of tiles has a broken record");
        const std::uint8_t kindByte = row.byte();
        const auto kind = static_cast<std::uint8_t>(kindByte >> kKindShift);
        if (kind == kKindEnd)
            return;
        if ((kindByte & kColumnMask) != std::size_t(tx) % kColumnWrap || tx > lastColumn)
            corrupt("a tile isn't where its row says");
        if (kind == kKindEmpty) {
            tx += row.word() + 1;
            if (tx > lastColumn + 1)
                corrupt("a row's empty tiles run past the layer");
        } else if (kind == kKindConstant) {
            std::uint16_t value[kChannels];
            for (int c = 0; c < plane.channels; ++c)
                value[c] = row.word();
            for (std::size_t i = 0; i < tileValues; ++i)
                tile[i] = value[i % std::size_t(plane.channels)];
            placeTile(tile, tx++, ty, plane);
        } else if (kind == kKindTile) {
            const std::uint16_t size = row.word();
            unpackDeltas(row.bytes(size), plane.channels, kTilePixels, deltas);
            rebuildTile(deltas, plane.channels, tile);
            placeTile(tile, tx++, ty, plane);
        } else {
            fail(DOODLEBOLD_ERROR_UNSUPPORTED, "a layer's pixels are stored in a way this plugin doesn't know yet");
        }
    }
}

}

void unpackDeltas(std::span<const std::uint8_t> in, int channels, std::size_t count, std::span<std::int16_t> out) {
    BitReader bits(in);
    for (int c = 0; c < channels; ++c)
        unpackChannel(bits, c, channels, count, out);
}

StoredPlane readSai2Tiles(std::span<const std::uint8_t> part, Rect tiles, int channels, int canvasWidth, int canvasHeight) {
    // A layer with nothing in it has no tiles, and its part is 4 zero bytes without "dpcm" (SAI2's empty.sai2).
    if (tiles.empty())
        return StoredPlane{{}, channels, {}};
    if (part.size() < sizeof kTilesMagic || std::memcmp(part.data(), kTilesMagic, sizeof kTilesMagic) != 0)
        fail(DOODLEBOLD_ERROR_UNSUPPORTED, "a layer's pixels are stored in a way this plugin doesn't know yet");
    const std::size_t rowsAt = sizeof kTilesMagic + std::size_t(tiles.height) * sizeof(std::uint32_t);
    if (rowsAt > part.size())
        corrupt("a layer's pixels end too soon");
    StoredPlane plane;
    plane.channels = channels;
    const std::int64_t left = std::int64_t{tiles.x} * kTileSide, top = std::int64_t{tiles.y} * kTileSide;
    const std::int64_t x0 = std::max<std::int64_t>(left, 0), y0 = std::max<std::int64_t>(top, 0);
    const std::int64_t x1 = std::min<std::int64_t>(left + std::int64_t{tiles.width} * kTileSide, canvasWidth);
    const std::int64_t y1 = std::min<std::int64_t>(top + std::int64_t{tiles.height} * kTileSide, canvasHeight);
    if (x1 > x0 && y1 > y0) {
        plane.rect = {static_cast<int>(x0), static_cast<int>(y0), static_cast<int>(x1 - x0), static_cast<int>(y1 - y0)};
        plane.values.assign(std::size_t(plane.rect.width) * std::size_t(plane.rect.height) * std::size_t(channels), 0);
    }
    std::size_t at = rowsAt;
    for (int row = 0; row < tiles.height; ++row) {
        std::uint32_t size;
        std::memcpy(&size, part.data() + sizeof kTilesMagic + std::size_t(row) * sizeof size, sizeof size);
        if (size > part.size() - at)
            corrupt("a layer's rows of tiles run past its end");
        if (!plane.rect.empty())
            readRow(RowReader(part.subspan(at, size)), tiles.x, tiles.y + row, tiles.x + tiles.width - 1, plane);
        at += size;
    }
    return plane;
}

}
