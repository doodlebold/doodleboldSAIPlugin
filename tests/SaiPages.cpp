#include "SaiPages.h"

#include "SaiCipher.h"
#include "TestCipher.h"

#include <sai.hpp>

#include <cstring>

namespace sai_test {

using sai_plugin::kPageSize;
using sai_plugin::kTableSpan;

namespace {

std::uint32_t& checksumOf(PlainPages& plain, std::size_t i) {
    return plain.pages[i - i % kTableSpan].entries[i % kTableSpan].checksum;
}

PlainPages copyPages(const std::vector<std::uint8_t>& file) {
    PlainPages plain;
    plain.pages.resize(file.size() / kPageSize);
    for (std::size_t i = 0; i < plain.pages.size(); ++i)
        std::memcpy(plain.pages[i].u8.data(), file.data() + i * kPageSize, kPageSize);
    return plain;
}

}

PlainPages decryptAll(const std::vector<std::uint8_t>& file) {
    PlainPages plain = copyPages(file);
    const auto withLibsai = [](sai_plugin::Page& page, auto decrypt) {
        sai::VirtualPage theirs;
        std::memcpy(theirs.u8.data(), page.u8.data(), kPageSize);
        decrypt(theirs);
        std::memcpy(page.u8.data(), theirs.u8.data(), kPageSize);
    };
    for (std::size_t t = 0; t < plain.pages.size(); t += kTableSpan)
        withLibsai(plain.pages[t], [t](sai::VirtualPage& p) { p.DecryptTable(static_cast<std::uint32_t>(t)); });
    for (std::size_t i = 0; i < plain.pages.size(); ++i)
        if (!sai_plugin::isTablePage(i)) {
            const std::uint32_t checksum = checksumOf(plain, i);
            withLibsai(plain.pages[i], [checksum](sai::VirtualPage& p) { p.DecryptData(checksum); });
        }
    return plain;
}

PlainPages decryptAllWithPlugin(const std::vector<std::uint8_t>& file) {
    PlainPages plain = copyPages(file);
    for (std::size_t t = 0; t < plain.pages.size(); t += kTableSpan)
        sai_plugin::decryptTable(plain.pages[t], static_cast<std::uint32_t>(t));
    for (std::size_t i = 0; i < plain.pages.size(); ++i)
        if (!sai_plugin::isTablePage(i))
            sai_plugin::decryptData(plain.pages[i], checksumOf(plain, i));
    return plain;
}

std::vector<std::uint8_t> encryptAll(PlainPages plain) {
    auto& pages = plain.pages;
    for (std::size_t i = 0; i < pages.size(); ++i)
        if (!sai_plugin::isTablePage(i) && checksumOf(plain, i) != 0)
            checksumOf(plain, i) = sai_plugin::pageChecksum(pages[i]);
    for (std::size_t t = 0; t < pages.size(); t += kTableSpan)
        pages[t].entries[0].checksum = sai_plugin::tableChecksum(pages[t]);
    std::vector<std::uint8_t> out(pages.size() * kPageSize);
    for (std::size_t i = 0; i < pages.size(); ++i) {
        sai_plugin::Page page = pages[i];
        if (sai_plugin::isTablePage(i))
            encryptTable(page, static_cast<std::uint32_t>(i));
        else
            encryptData(page, checksumOf(plain, i));
        std::memcpy(out.data() + i * kPageSize, page.u8.data(), kPageSize);
    }
    return out;
}

}
