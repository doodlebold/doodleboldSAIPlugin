// The owner's own SAI and SAI2 files, which stay out of this repository: run only when SAI_PLUGIN_PRIVATE_SAMPLES names
// their folder. Every .sai2 there is opened and composited (Normal layers, opacity, visibility, masks) and compared with the
// flattened picture SAI2 keeps in the file ("intg"), decoded by libsai; every .sai there must open; and damaged copies of
// each must give an error code or a picture, never a crash.
#include "Composite.h"
#include "FakeHost.h"

#include <gtest/gtest.h>

#include <sai2.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace sai_test {

namespace {

std::vector<std::filesystem::path> privateFiles(const std::string& extension) {
    std::vector<std::filesystem::path> out;
    const char* folder = SAI_PRIVATE_SAMPLES;
    if (!*folder || !std::filesystem::is_directory(folder))
        return out;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder))
        if (entry.path().extension() == extension)
            out.push_back(entry.path());
    return out;
}

// SAI2's own flattened picture of the file, RGBA 8 bits, by libsai; empty when the file has none.
std::vector<std::uint8_t> flattened(const std::vector<std::uint8_t>& file) {
    std::vector<std::uint8_t> rgba;
    sai2::IterateCanvasData(std::as_bytes(std::span(file)), [&](const sai2::CanvasHeader& h, const sai2::CanvasEntry& e, std::span<const std::byte> b) {
        if (e.Type != sai2::CanvasDataType::ThumbnailLossless)
            return true;
        const auto [bgra, w, hh] = sai2::ExtractDpcmToBGRA(h, b);
        rgba.resize(bgra.size());
        for (std::size_t i = 0; i < bgra.size(); i += 4) {
            rgba[i] = std::to_integer<std::uint8_t>(bgra[i + 2]);
            rgba[i + 1] = std::to_integer<std::uint8_t>(bgra[i + 1]);
            rgba[i + 2] = std::to_integer<std::uint8_t>(bgra[i]);
            rgba[i + 3] = std::to_integer<std::uint8_t>(bgra[i + 3]);
        }
        return false;
    });
    return rgba;
}

}

TEST(PrivateSamples, Sai2LayersCompositeToSai2sOwnPicture) {
    Plugin plugin;
    const auto files = privateFiles(".sai2");
    if (files.empty())
        GTEST_SKIP() << "no private samples";
    for (const auto& path : files) {
        const auto bytes = readBytes(path);
        const ReadResult r = plugin.read(bytes, Plugin::kSai2);
        ASSERT_EQ(r.code, DOODLEBOLD_OK) << path << ": " << r.error;
        const auto expected = flattened(bytes);
        // Files whose notes say something wasn't kept (text, effects …) can't match the picture SAI2 kept.
        if (!compositeApplies(r.picture) || !r.notes.empty() || expected.empty())
            continue;
        const auto got = composite(r.picture);
        double most = 0;
        for (std::size_t i = 0; i < got.size(); i += 4) {
            most = std::max(most, std::abs(got[i + 3] * kMax8 - expected[i + 3]));
            if (expected[i + 3] > 0)
                for (int c = 0; c < 3; ++c)
                    most = std::max(most, std::abs(got[i + std::size_t(c)] * kMax8 - expected[i + std::size_t(c)]));
        }
        EXPECT_LE(most, 1.0) << path;
    }
}

TEST(PrivateSamples, SaiFilesOpen) {
    Plugin plugin;
    const auto files = privateFiles(".sai");
    if (files.empty())
        GTEST_SKIP() << "no private samples";
    for (const auto& path : files)
        EXPECT_EQ(plugin.read(readBytes(path)).code, DOODLEBOLD_OK) << path;
}

TEST(PrivateSamples, DamagedSai2GivesAnErrorOrAPicture) {
    constexpr int kDamagedCopies = 200;
    Plugin plugin;
    const auto files = privateFiles(".sai2");
    if (files.empty())
        GTEST_SKIP() << "no private samples";
    std::mt19937 random(11);
    for (const auto& path : files) {
        const auto bytes = readBytes(path);
        for (int copy = 0; copy < kDamagedCopies; ++copy) {
            auto damaged = bytes;
            for (int c = 0; c < 1 + int(random() % 8); ++c)
                damaged[random() % damaged.size()] = static_cast<std::uint8_t>(random());
            const int code = plugin.read(damaged, Plugin::kSai2).code;
            EXPECT_TRUE(code >= DOODLEBOLD_OK && code <= DOODLEBOLD_ERROR_OUT_OF_MEMORY) << path << " copy " << copy;
        }
    }
}

}
