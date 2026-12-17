// Damaged files: the plugin must answer with an error code, never crash, hang or read past what it was given. The contents
// are changed under valid checksums (decrypted, changed, encrypted again), so the damage reaches the parsers behind them.
#include "FakeHost.h"
#include "SaiPages.h"
#include "SaiVfs.h"

#include <gtest/gtest.h>

#include <random>

namespace sai_test {

namespace {

// How many damaged copies of each sample are tried: enough to reach every parser many times over, quick enough to run on
// every build.
constexpr int kDamagedCopies = 400;

using sai_plugin::kPageSize;
using sai_plugin::kTableSpan;

bool isKnownCode(int code) {
    return code >= DOODLEBOLD_OK && code <= DOODLEBOLD_ERROR_OUT_OF_MEMORY;
}

}

TEST(Robustness, TruncatedFilesAreRefused) {
    Plugin plugin;
    const auto bytes = readBytes(fixture("512-red-masked.sai"));
    for (std::size_t size = 0; size < bytes.size(); size += kPageSize / 2) {
        const std::vector<std::uint8_t> cut(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size));
        EXPECT_NE(plugin.read(cut).code, DOODLEBOLD_OK) << size;
    }
}

TEST(Robustness, DamageBehindValidChecksumsGivesAnErrorOrAPicture) {
    Plugin plugin;
    for (const char* name : {"gradient-x.sai", "512-100-layer-folder.sai", "512-red-masked.sai"}) {
        const PlainPages plain = decryptAll(readBytes(fixture(name)));
        std::mt19937 random(7);
        for (int copy = 0; copy < kDamagedCopies; ++copy) {
            PlainPages damaged = plain;
            const int changes = 1 + int(random() % 8);
            for (int c = 0; c < changes; ++c) {
                std::size_t page = 1 + random() % (damaged.pages.size() - 1);
                if (page % kTableSpan == 0)
                    ++page;
                damaged.pages[page].u8[random() % kPageSize] = static_cast<std::uint8_t>(random());
            }
            const ReadResult r = plugin.read(encryptAll(damaged));
            EXPECT_TRUE(isKnownCode(r.code)) << name << " copy " << copy;
        }
    }
}

}
