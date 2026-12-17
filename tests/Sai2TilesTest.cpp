// SAI2's tile bitstream and its rebuilding, on hand-made input.
#include "Sai2Format.h"
#include "Sai2Tiles.h"
#include "SaiError.h"

#include <gtest/gtest.h>

#include <cstring>

namespace sai_test {

using namespace sai_plugin;

namespace {

// A row of tiles part with one tile row: "dpcm", its size, then `row`.
std::vector<std::uint8_t> partWithRow(const std::vector<std::uint8_t>& row) {
    std::vector<std::uint8_t> part = {'d', 'p', 'c', 'm'};
    const auto size = static_cast<std::uint32_t>(row.size());
    part.insert(part.end(), reinterpret_cast<const std::uint8_t*>(&size), reinterpret_cast<const std::uint8_t*>(&size) + sizeof size);
    part.insert(part.end(), row.begin(), row.end());
    return part;
}

}

// 0x80 0xFD: opcode 15 (seven 0 bits, a 1, then 1), then 126 in seven bits: a run of 126 + 8 zeros.
TEST(Sai2Tiles, ARunOfZeros) {
    const std::vector<std::uint8_t> in = {0x80, 0xFD};
    std::vector<std::int16_t> out(134, -1);
    unpackDeltas(in, 1, 134, out);
    for (const std::int16_t v : out)
        EXPECT_EQ(v, 0);
}

// Opcode 1 (bits 1, 1), then 1 value bit 0 and a sign bit 0: +1; then opcode 1 with value bit 1, sign 1: −2. Bits from the
// lowest: 1 1 0 0 | 1 1 1 1 = 0b11110011.
TEST(Sai2Tiles, SmallSignedValues) {
    const std::vector<std::uint8_t> in = {0b11110011};
    std::vector<std::int16_t> out(2);
    unpackDeltas(in, 1, 2, out);
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], -2);
}

TEST(Sai2Tiles, CodesPastTheEndAreRefused) {
    const std::vector<std::uint8_t> in = {0x80, 0xFD};
    std::vector<std::int16_t> out(200);
    EXPECT_THROW(unpackDeltas(in, 1, 200, out), FormatError);
    EXPECT_THROW(unpackDeltas({}, 1, 1, out), FormatError);
}

// A constant tile (0x5_), one empty tile (0x0_ with 0), then the end (0xF_): the first tile filled, the second empty.
TEST(Sai2Tiles, ConstantAndEmptyTiles) {
    const std::vector<std::uint8_t> row = {0xFF, 0x50, 0x00, 0x20, 0xFF, 0x01, 0x00, 0x00, 0xFF, 0xF2};
    const StoredPlane plane = readSai2Tiles(partWithRow(row), {0, 0, 2, 1}, 1, 64, 32);
    ASSERT_EQ(plane.rect.width, 64);
    EXPECT_EQ(plane.values[0], 0x2000);
    EXPECT_EQ(plane.values[31 * 64 + 31], 0x2000);
    EXPECT_EQ(plane.values[32], 0);
}

TEST(Sai2Tiles, ATileInTheWrongColumnIsRefused) {
    const std::vector<std::uint8_t> row = {0xFF, 0x53, 0x00, 0x20, 0xFF, 0xF1};
    EXPECT_THROW(readSai2Tiles(partWithRow(row), {0, 0, 1, 1}, 1, 32, 32), FormatError);
}

}
