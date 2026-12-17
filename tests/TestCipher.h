#pragma once

// Encrypting SAI v1 pages, for the tests only: the plugin never writes SAI files. The inverse of the plugin's decryption, so
// tests can change a file's contents and keep its checksums right.
#include "SaiFormat.h"

#include <cstdint>

namespace sai_test {

void encryptTable(sai_plugin::Page& page, std::uint32_t pageIndex);
void encryptData(sai_plugin::Page& page, std::uint32_t checksum);

}
