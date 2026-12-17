#include "SaiCipher.h"

#include <bit>

namespace sai_plugin {

namespace {

// How far the running checksum turns before each word.
constexpr int kChecksumRotation = 1;
// Every checksum has its lowest bit set, so 0 can mean "unused" in a table.
constexpr std::uint32_t kChecksumMark = 1;

}

std::uint32_t keySum(std::uint32_t vector) {
    constexpr int kBytesPerWord = sizeof vector;
    constexpr int kBitsPerByte = 8;
    constexpr std::uint32_t kByteMask = 0xFFu;
    std::uint32_t sum = 0;
    for (int byte = 0; byte < kBytesPerWord; ++byte)
        sum += kFileKey[(vector >> (kBitsPerByte * byte)) & kByteMask];
    return sum;
}

std::uint32_t pageChecksum(const Page& page) {
    std::uint32_t sum = 0;
    for (const std::uint32_t word : page.u32)
        sum = std::rotl(sum, kChecksumRotation) ^ word;
    return sum | kChecksumMark;
}

std::uint32_t tableChecksum(const Page& table) {
    Page copy = table;
    copy.u32[0] = 0;
    return pageChecksum(copy);
}

void decryptTable(Page& page, std::uint32_t pageIndex) {
    std::uint32_t previous = tableOf(pageIndex);
    for (std::uint32_t& word : page.u32) {
        const std::uint32_t cipher = word;
        word = std::rotl(cipher ^ previous ^ keySum(previous), kTableWordRotation);
        previous = cipher;
    }
}

void decryptData(Page& page, std::uint32_t checksum) {
    std::uint32_t previous = checksum;
    for (std::uint32_t& word : page.u32) {
        const std::uint32_t cipher = word;
        word = cipher - (previous ^ keySum(previous));
        previous = cipher;
    }
}

}
