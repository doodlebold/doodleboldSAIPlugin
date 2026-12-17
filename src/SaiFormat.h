#pragma once

// The structures of a PaintTool SAI v1 file, as libsai's README (third_party/libsai/README.md) describes them and libsai's
// sample files show them. This repository's own definitions: the plugin doesn't link libsai.
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace sai_plugin {

static_assert(std::endian::native == std::endian::little, "SAI files are little-endian and are read here as they lie");

// A four-letter tag as a SAI file stores it: a little-endian word whose top byte is the first letter ("reso" is stored as
// the bytes "oser").
constexpr std::uint32_t tag(const char (&letters)[5]) {
    return (std::uint32_t(std::uint8_t(letters[0])) << 24) | (std::uint32_t(std::uint8_t(letters[1])) << 16) |
           (std::uint32_t(std::uint8_t(letters[2])) << 8) | std::uint32_t(std::uint8_t(letters[3]));
}

// The same four letters stored first letter first ("BM32" as the bytes "BM32").
constexpr std::uint32_t bytesTag(const char (&letters)[5]) {
    return std::uint32_t(std::uint8_t(letters[0])) | (std::uint32_t(std::uint8_t(letters[1])) << 8) |
           (std::uint32_t(std::uint8_t(letters[2])) << 16) | (std::uint32_t(std::uint8_t(letters[3])) << 24);
}

// The kinds of layer in "laytbl", "subtbl" and a layer file's header.
enum class LayerType : std::uint32_t {
    Layer = 0x03,     // raster
    Linework = 0x05,  // vector
    Mask = 0x06,
    Set = 0x08,  // a folder
};

#pragma pack(push, 1)

// One entry of a folder in the file system: a file or a folder, by name, first page and size.
struct FolderEntry {
    enum class Kind : std::uint8_t { Folder = 0x10, File = 0x80 };

    std::uint32_t flags;  // 0 ends the folder
    char name[32];
    std::uint8_t unused1[2];
    Kind kind;
    std::uint8_t unused2;
    std::uint32_t firstPage;
    std::uint32_t size;       // bytes; a folder's is 64 for each entry in it
    std::uint64_t timestamp;  // a Windows FILETIME
    std::uint64_t unknown;
};
static_assert(sizeof(FolderEntry) == 64);

// A table page's entry for each page of its span.
struct PageEntry {
    std::uint32_t checksum;  // 0: the page isn't used
    std::uint32_t nextPage;  // the next page of the same file or folder; 0 at the end
};

// Where a layer lies: its pixels' grid, always whole 32-pixel tiles.
struct LayerBounds {
    std::int32_t x;
    std::int32_t y;
    std::uint32_t width;
    std::uint32_t height;
};

// What a layer file starts with.
struct LayerHeader {
    std::uint32_t type;  // a LayerType
    std::uint32_t id;
    LayerBounds bounds;
    std::uint32_t unknown;
    std::uint8_t opacity;  // 0 to 100
    std::uint8_t visible;
    std::uint8_t preserveOpacity;
    std::uint8_t clipping;
    std::uint8_t unknown2;
    std::uint32_t blending;  // a BlendMode
};
static_assert(sizeof(LayerHeader) == 37);

// One layer of "laytbl" or "subtbl".
struct LayerTableEntry {
    std::uint32_t id;
    std::uint16_t type;  // a LayerType
    std::uint16_t unknown;
};

#pragma pack(pop)

inline constexpr std::size_t kPageSize = 4096;
// Every page whose index is a multiple of this is a table of the checksums and links of the pages after it.
inline constexpr std::uint32_t kTableSpan = kPageSize / sizeof(PageEntry);

// A 4096-byte page, seen as words, as a table or as folder entries.
union Page {
    std::array<std::uint8_t, kPageSize> u8;
    std::array<std::uint32_t, kPageSize / sizeof(std::uint32_t)> u32;
    std::array<PageEntry, kTableSpan> entries;
    std::array<FolderEntry, kPageSize / sizeof(FolderEntry)> folder;
};
static_assert(sizeof(Page) == kPageSize);

inline constexpr bool isTablePage(std::size_t index) {
    return index % kTableSpan == 0;
}

inline constexpr std::uint32_t tableOf(std::uint32_t index) {
    return index - index % kTableSpan;
}

}
