#pragma once

// SAI's blend modes and the keys Doodlebold's plugin API names its own with (src/core/layers/BlendMode.cpp there). SAI v1 keeps
// a mode as a tag stored last letter first, SAI2 first letter first; the letters are mostly the same.
#include <cstdint>

namespace sai_plugin {

// The Doodlebold key for a mode; nullptr for one Doodlebold has no match for or isn't known.
const char* doodleboldBlendKey(std::uint32_t saiMode);       // SAI v1
const char* doodleboldBlendKeySai2(std::uint32_t sai2Mode);  // SAI2

}
