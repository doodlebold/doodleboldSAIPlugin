// SAI v1's cipher, against libsai's and against files SAI wrote; and reading from several threads at once.
#include "FakeHost.h"
#include "SaiPages.h"

#include <gtest/gtest.h>

#include <thread>

namespace sai_test {

namespace {

const char* const kSampleFiles[] = {"gradient-x.sai", "gradient-x-all-blend-modes.sai", "512-100-layer-folder.sai",
                                    "512-red-masked.sai", "512-red.sai", "512-vector-red-x.sai"};

}

// The plugin's decryption against libsai's: every page of every sample the same.
TEST(Cipher, DecryptionAgreesWithLibsai) {
    for (const char* name : kSampleFiles) {
        const auto bytes = readBytes(fixture(name));
        const PlainPages theirs = decryptAll(bytes), ours = decryptAllWithPlugin(bytes);
        ASSERT_EQ(theirs.pages.size(), ours.pages.size());
        for (std::size_t i = 0; i < ours.pages.size(); ++i)
            EXPECT_EQ(ours.pages[i].u8, theirs.pages[i].u8) << name << " page " << i;
    }
}

// The tests' own encryption, which the damage tests rely on, against SAI's: every page of every sample, decrypted and
// encrypted again, is the same to the byte.
TEST(Cipher, TestEncryptionGivesBackSaisOwnBytes) {
    for (const char* name : kSampleFiles) {
        const auto bytes = readBytes(fixture(name));
        EXPECT_EQ(encryptAll(decryptAll(bytes)), bytes) << name;
    }
}

// Doodlebold may call read() from several threads at once: each call keeps its own state. Half the threads read SAI v1,
// half SAI2, and each must agree with the same read done on one thread.
TEST(Cipher, ReadsFromSeveralThreadsAtOnceAgree) {
    constexpr int kThreads = 8;
    Plugin plugin;
    const std::vector<std::uint8_t> files[2] = {readBytes(fixture("gradient-x-all-blend-modes.sai")), readBytes(laboratoryFixture("folder.sai2"))};
    const auto formatOf = [](int t) { return t % 2 == 0 ? Plugin::kSai : Plugin::kSai2; };
    const ReadResult expected[2] = {plugin.read(files[0], Plugin::kSai), plugin.read(files[1], Plugin::kSai2)};
    std::vector<ReadResult> results(kThreads);
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t)
        threads.emplace_back([&, t] { results[std::size_t(t)] = plugin.read(files[t % 2], formatOf(t)); });
    for (std::thread& t : threads)
        t.join();
    for (int t = 0; t < kThreads; ++t) {
        const ReadResult& r = results[std::size_t(t)];
        const ReadResult& want = expected[t % 2];
        ASSERT_EQ(r.code, DOODLEBOLD_OK);
        ASSERT_EQ(r.picture.layers.size(), want.picture.layers.size());
        for (std::size_t i = 0; i < r.picture.layers.size(); ++i)
            EXPECT_EQ(r.picture.layers[i].pixels, want.picture.layers[i].pixels);
    }
}

}
