#pragma once

// The structures of a PaintTool SAI2 file (.sai2): libsai's sai2.hpp for the container, and for the layers what this
// repository learned from the owner's sample (docs/how-it-works.md, "SAI2"): checked by decoding every layer and compositing them,
// which matches SAI2's own flattened picture of the file within half an 8-bit step.
#include <cstddef>
#include <cstdint>

namespace sai_plugin {

#pragma pack(push, 1)

struct Sai2Header {
    char magic[16];  // "SAI-CANVAS-TYPE0"
    std::uint8_t colourMode;  // 0: colour (B, G, R, A tiles); 1: greyscale (grey and alpha), per libsai's open PR #30
    std::uint8_t backgroundFlags;
    std::uint8_t flags2;
    std::uint8_t flags3;
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t resolution;  // 16.16 fixed-point pixels per centimetre
    std::uint32_t partCount;
    std::uint32_t selectedLayer;
    std::uint32_t perspectiveRuler;  // the id of the active perspective ruler; 0 for none (libsai's open PR #30)
    std::uint32_t selectionSource;  // the id of the layer marked "Selection Source"; 0 for none
    std::uint64_t unknownB;
    std::uint8_t background[4];  // B, G, R, A: the paper's colour when it is kPaperColour
    std::uint32_t layerEffect;
};
static_assert(sizeof(Sai2Header) == 64);

// One entry of the table of parts after the header.
struct Sai2Part {
    std::uint32_t type;     // four letters, first letter first ("layr")
    std::uint32_t layerId;  // the layer the part belongs to; 0 for the canvas's own parts
    std::uint64_t offset;   // from the start of the file; a part ends where the next begins
};
static_assert(sizeof(Sai2Part) == 16);

// What a "layr" part starts with. Learned from samples SAI2 saved with one setting changed at a time.
struct Sai2Layer {
    std::uint32_t magic;       // "layr"
    std::uint32_t id;
    std::uint32_t unknown8;    // 0 in every sample
    std::uint32_t nameNumber;  // shown after the name: "Layer" with 1 is "Layer1"; 0 for none; kSai2CopyNumber for a copy
    std::uint32_t kind;        // "norm" a raster layer, "fold" a folder; four letters, first letter first
    std::int32_t moveX, moveY;  // how far the layer was moved, in pixels; the tiles below already hold it there
    std::int32_t tileX, tileY;  // where its pixels lie, in 32-pixel tiles; may be negative
    std::uint32_t tilesAcross, tilesDown;
    std::uint32_t blending;  // four letters ("norm", "mult", "pass" …)
    std::uint32_t opacity;   // 0 to 100
    std::uint8_t depth;      // how many folders it is in
    std::uint8_t locks;      // kSai2Lock… bits
    std::uint8_t visible;
    std::uint8_t flags;  // kSai2Clipping; every folder SAI2 saved also has 0x40 (perhaps "shown open")
};
static_assert(sizeof(Sai2Layer) == 56);

inline constexpr std::uint8_t kSai2Clipping = 0x01;

// A name number with this bit set belongs to a copy (Layer › Copy Layer): the name already holds the original's whole name,
// and SAI2 shows the rest of the number after it in brackets, "Folder1" with 0x80000002 as "Folder1(2)". Checked in SAI2 by
// copying layers and folders (copied-layers.sai2); renaming a layer stores 0 instead.
inline constexpr std::uint32_t kSai2CopyNumber = 0x80000000;

// The Lock buttons: transparency (SAI v1's "Preserve Opacity"), pixels, moving, and all.
inline constexpr std::uint8_t kSai2LockTransparency = 0x01;
inline constexpr std::uint8_t kSai2LockPixels = 0x02;
inline constexpr std::uint8_t kSai2LockMove = 0x04;
inline constexpr std::uint8_t kSai2LockAll = 0x80;
// The value of an "lmsk" tag: the layer's mask, where its tiles lie, and whether it is on.
// The value of an "lflo" tag: a floating selection (cut out and being moved, not yet dropped) on the layer, its pixels in the
// "fpix" part of that id. Checked with a floating selection SAI2 saved (floating.sai2); libsai's open PR #31 reads it the same.
struct Sai2Floating {
    std::uint32_t id;
    std::int32_t tileX, tileY;
    std::uint32_t tilesAcross, tilesDown;
};
static_assert(sizeof(Sai2Floating) == 20);

struct Sai2MaskLink {
    std::uint32_t maskId;  // the "mpix" part's layer id
    std::int32_t tileX, tileY;
    std::uint32_t tilesAcross, tilesDown;
    std::uint8_t unknown20;
    std::uint8_t enabled;
    std::uint8_t unknown22;  // 1 in every sample (perhaps "linked to the layer")
    std::uint8_t unknown23;
};
static_assert(sizeof(Sai2MaskLink) == 24);

// The header's colour mode: only colour canvases are read.
inline constexpr std::uint8_t kSai2ColourCanvas = 0;

// The header's background byte: bit 0 says the paper is shown; its high nibble then says which colour.
inline constexpr std::uint8_t kSai2PaperShown = 0x01;
inline constexpr int kSai2PaperKindShift = 4;
enum Sai2Paper : std::uint8_t { kPaperWhite = 0, kPaperBlack = 1, kPaperColour = 2 };

#pragma pack(pop)

inline constexpr char kSai2Magic[] = "SAI-CANVAS-TYPE0";
inline constexpr std::size_t kSai2MagicBytes = 16;

// Pixels and masks keep 0 to this, where SAI v1 keeps 0 to 255.
inline constexpr std::uint32_t kSai2Full = 0x4000;

// Centimetres in an inch: the header's resolution is per centimetre.
inline constexpr double kCentimetresPerInch = 2.54;

}
