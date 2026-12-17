#include "TestCipher.h"

#include "SaiCipher.h"

#include <bit>

namespace sai_test {

void encryptTable(sai_plugin::Page& page, std::uint32_t pageIndex) {
    std::uint32_t previous = sai_plugin::tableOf(pageIndex);
    for (std::uint32_t& word : page.u32) {
        word = std::rotr(word, sai_plugin::kTableWordRotation) ^ previous ^ sai_plugin::keySum(previous);
        previous = word;
    }
}

void encryptData(sai_plugin::Page& page, std::uint32_t checksum) {
    std::uint32_t previous = checksum;
    for (std::uint32_t& word : page.u32) {
        word += previous ^ sai_plugin::keySum(previous);
        previous = word;
    }
}

}
