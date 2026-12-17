#pragma once

// A SAI v1 file's pages decrypted whole and encrypted again, for tests: to check the plugin's cipher against libsai's and
// against files SAI wrote, and to change a file's contents while keeping its checksums right.
#include "SaiFormat.h"

#include <cstdint>
#include <vector>

namespace sai_test {

struct PlainPages {
    std::vector<sai_plugin::Page> pages;  // decrypted; tables included
};

// Decrypts with libsai's own functions, independent of the plugin's.
PlainPages decryptAll(const std::vector<std::uint8_t>& file);

// Decrypts with the plugin's functions.
PlainPages decryptAllWithPlugin(const std::vector<std::uint8_t>& file);

// Encrypts with the plugin's functions, after setting every checksum in the tables from the pages.
std::vector<std::uint8_t> encryptAll(PlainPages plain);

}
