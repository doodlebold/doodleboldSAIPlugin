#pragma once

// A SAI v1 layer file's header and tags (libsai's LayerHeader and its README's "serialization streams"), read. The pixels that follow a raster layer's tags are SaiRaster's.
#include "SaiFormat.h"

#include <cstdint>
#include <string>
#include <vector>

namespace sai_plugin {

class VfsFile;

// The inset of the canvas inside a layer's pixels: in every file of libsai's samples, a layer's bounds start at 0, 0 and the
// canvas's top-left pixel is its pixel 8, 8 (checked against SAI's own PNG export of gradient-x.sai, to the bit).
inline constexpr int kLayerInset = 8;

// The longest name a layer has: its "name" tag's size in every file SAI wrote that we have, the text ending with a 0 byte.
inline constexpr std::size_t kNameBytes = 256;

struct LayerTags {
    std::string name;            // the bytes as SAI wrote them, up to the first 0
    std::uint32_t parentFolder;  // "pfid": the folder the layer is in; 0 for none
    std::uint32_t parentLayer;   // "plid": the layer a mask belongs to; 0 for none
    bool hasTexture = false;     // "texn": a paper texture is set
    bool hasFringe = false;      // "peff": the watercolour edge is on
};

// Reads the header and the tags, leaving `file` at what follows them.
LayerHeader readLayerHeader(VfsFile& file);
LayerTags readLayerTags(VfsFile& file);

}
