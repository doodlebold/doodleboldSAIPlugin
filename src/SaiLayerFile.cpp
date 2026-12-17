#include "SaiLayerFile.h"

#include "SaiError.h"
#include "SaiVfs.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace sai_plugin {

namespace {

// The byte of "peff" that says whether the watercolour edge is on.
constexpr std::size_t kFringeEnabledByte = 0;

std::uint32_t readParentId(VfsFile& file, std::uint32_t size) {
    if (size < sizeof(std::uint32_t))
        fail(DOODLEBOLD_ERROR_CORRUPT, "a layer's parent tag is too short");
    const auto id = file.read<std::uint32_t>();
    file.skip(size - sizeof id);
    return id;
}

std::string readName(VfsFile& file, std::uint32_t size) {
    std::array<char, kNameBytes> bytes{};
    const std::size_t take = std::min<std::size_t>(size, bytes.size());
    file.read(bytes.data(), take);
    file.skip(size - take);
    return std::string(bytes.data(), strnlen(bytes.data(), take));
}

bool readFringeOn(VfsFile& file, std::uint32_t size) {
    if (size <= kFringeEnabledByte) {
        file.skip(size);
        return false;
    }
    file.skip(kFringeEnabledByte);
    const auto on = file.read<std::uint8_t>();
    file.skip(size - kFringeEnabledByte - 1);
    return on != 0;
}

}

LayerHeader readLayerHeader(VfsFile& file) {
    return file.read<LayerHeader>();
}

LayerTags readLayerTags(VfsFile& file) {
    LayerTags tags{};
    for (;;) {
        const auto name = file.read<std::uint32_t>();
        if (name == 0)
            return tags;
        const auto size = file.read<std::uint32_t>();
        if (size > file.left())
            fail(DOODLEBOLD_ERROR_CORRUPT, "a layer's tag is longer than the layer");
        switch (name) {
        case tag("name"): tags.name = readName(file, size); break;
        case tag("pfid"): tags.parentFolder = readParentId(file, size); break;
        case tag("plid"): tags.parentLayer = readParentId(file, size); break;
        case tag("peff"): tags.hasFringe = readFringeOn(file, size); break;
        case tag("texn"): tags.hasTexture = true, file.skip(size); break;
        default: file.skip(size); break;
        }
    }
}

}
