#pragma once

// The block cipher of a SAI v1 file, as libsai's README describes it. A table page is chained word to word from its own
// index, a data page from its checksum (kept in its table); both mix in the file key's words that the chaining word's four
// bytes pick out.
#include "SaiFormat.h"

#include <array>
#include <cstdint>

namespace sai_plugin {

inline constexpr std::size_t kKeyWords = 256;

// How far a table word is rotated after the key is taken off it.
inline constexpr int kTableWordRotation = 16;
extern const std::array<std::uint32_t, kKeyWords> kFileKey;

// A page's checksum: its words rotated and xored together, the lowest bit set. A table's own leaves its first word out.
std::uint32_t pageChecksum(const Page& page);
std::uint32_t tableChecksum(const Page& table);

// The key words the four bytes of `vector` pick out, added: what each word is chained with.
std::uint32_t keySum(std::uint32_t vector);

void decryptTable(Page& page, std::uint32_t pageIndex);
void decryptData(Page& page, std::uint32_t checksum);

}
