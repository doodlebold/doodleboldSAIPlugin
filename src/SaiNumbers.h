#pragma once

// Numbers both the reader and the writer use.
#include <cstddef>
#include <cstdint>

namespace sai_plugin {

// SAI keeps 8 bits a channel, the plugin API 16.
inline constexpr std::uint32_t kMax8 = 255;
inline constexpr std::uint32_t kMax16 = 65535;
// Widens an 8-bit value to 16 bits exactly: 255 × 257 = 65535.
inline constexpr std::uint32_t kWiden8To16 = 257;

// The plugin API's pixels: R, G, B, A.
inline constexpr std::size_t kChannels = 4;
inline constexpr std::size_t kAlphaChannel = 3;

// SAI and the plugin API both count opacity from 0 to this.
inline constexpr std::int32_t kMostOpacity = 100;

// "reso" keeps the resolution as a 16.16 fixed-point number of dots per inch.
inline constexpr double kFixedPointOne = 65536.0;

// A layer's file name in "layers" and "sublayers": its id in 8 lower-case hex digits.
inline constexpr const char* kLayerFileName = "%08x";
inline constexpr std::size_t kLayerFileNameBytes = 9;

}
