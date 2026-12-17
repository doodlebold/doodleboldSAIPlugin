// Opening SAI2 files made in SAI2 (fixtures/sai2-lab), each differing from a base by one setting, and comparing with SAI2's
// own PNG exports of them.
#include "Composite.h"
#include "FakeHost.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <stb_image.h>

namespace sai_test {

namespace {

constexpr int kWiden8To16 = 257;

ReadResult open(const std::string& name) {
    return Plugin().read(readBytes(laboratoryFixture(name)), Plugin::kSai2);
}

// SAI2's export, RGBA (alpha 255 where it has none).
std::vector<std::uint8_t> exported(const std::string& name, int& width, int& height) {
    int channels = 0;
    stbi_uc* data = stbi_load(laboratoryFixture(name).string().c_str(), &width, &height, &channels, 4);
    std::vector<std::uint8_t> out(data, data + std::size_t(width) * std::size_t(height) * 4);
    stbi_image_free(data);
    return out;
}

// The largest difference between the plugin's layers, composited, and SAI2's export, in 8-bit steps.
double largestDifference(const std::string& name) {
    const ReadResult r = open(name + ".sai2");
    EXPECT_EQ(r.code, DOODLEBOLD_OK) << name << ": " << r.error;
    int width = 0, height = 0;
    const auto png = exported(name + ".png", width, height);
    EXPECT_EQ(width, r.picture.width);
    EXPECT_EQ(height, r.picture.height);
    if (width != r.picture.width || height != r.picture.height)
        return kMax8;
    const auto got = composite(r.picture);
    double most = 0;
    for (std::size_t i = 0; i < got.size(); i += 4) {
        const double a = got[i + 3];
        most = std::max(most, std::abs(a * kMax8 - png[i + 3]));
        if (png[i + 3] > 0)
            for (int c = 0; c < 3; ++c)
                most = std::max(most, std::abs(got[i + std::size_t(c)] * kMax8 - png[i + std::size_t(c)]));
    }
    return most;
}

bool hasNoteContaining(const ReadResult& r, const std::string& text) {
    return std::any_of(r.notes.begin(), r.notes.end(), [&](const std::string& n) { return n.find(text) != std::string::npos; });
}

}

// Every sample whose layers are Normal and unclipped, composited, matches SAI2's export within one 8-bit step.
TEST(OpenSai2, NormalSamplesMatchSai2sExports) {
    for (const char* name : {"base", "alpha", "large", "odd-size", "two-layers", "opacity", "hidden", "name", "folder", "folder-pass",
                             "mask", "mask-off", "moved", "white", "black", "color-bg", "empty", "nested-folders", "folder-opacity",
                             "folder-hidden", "brush-stroke", "new-canvas", "ruler-perspective", "ruler-grid",
                             "ruler-symmetric", "floating", "copied-layers"})
        EXPECT_LE(largestDifference(name), 1.0) << name;
}

TEST(OpenSai2, BaseLayerAndCanvas) {
    const ReadResult r = open("base.sai2");
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    EXPECT_EQ(r.picture.width, 256);
    EXPECT_NEAR(r.picture.ppi, 72.0, 0.01);
    ASSERT_EQ(r.picture.layers.size(), 1u);
    EXPECT_EQ(r.picture.layers[0].name, "Layer1");  // stored as "Layer" and the number 1
    EXPECT_EQ(r.picture.background[3], 0);
    EXPECT_TRUE(r.notes.empty());
}

// SAI2 keeps colour premultiplied: its half-transparent red comes back as straight red at half alpha.
TEST(OpenSai2, HalfTransparentColourIsStraightened) {
    const ReadResult r = open("alpha.sai2");
    ASSERT_EQ(r.code, DOODLEBOLD_OK);
    const auto px = r.picture.layers[0].at(40, 40);
    EXPECT_EQ(px[0], 65535);
    EXPECT_EQ(px[1], 0);
    EXPECT_NEAR(px[3], 128 * kWiden8To16, 1);  // 0x2020 of 0x4000, widened, rounds one 16-bit step low
}

TEST(OpenSai2, LayerSettings) {
    EXPECT_EQ(open("opacity.sai2").picture.layers[0].opacity, 50);
    EXPECT_FALSE(open("hidden.sai2").picture.layers[1].visible);
    EXPECT_TRUE(open("clipped.sai2").picture.layers[1].clipping);
    EXPECT_FALSE(open("two-layers.sai2").picture.layers[1].clipping);
    const ReadResult named = open("name.sai2");
    ASSERT_EQ(named.picture.layers.size(), 2u);
    EXPECT_EQ(named.picture.layers[0].name, "\xE7\xB7\x9A\xE7\x94\xBB Test");
    EXPECT_EQ(named.picture.layers[1].name, "Layer2");
}

// Layer › Copy Layer keeps the original's whole name and marks the number as a copy's, which SAI2 shows in brackets.
TEST(OpenSai2, CopiesShowTheirNumberInBrackets) {
    const ReadResult r = open("copied-layers.sai2");
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    std::vector<std::string> names;
    for (const auto& layer : r.picture.layers)
        names.push_back(layer.name);
    EXPECT_EQ(names, (std::vector<std::string>{"Folder1", "Folder1(2)", "Folder1(3)", "Layer1", "Layer1(2)"}));
}

TEST(OpenSai2, FolderComesBeforeTheLayerInIt) {
    for (const auto& [name, blend] : {std::pair("folder.sai2", "normal"), std::pair("folder-pass.sai2", "passThrough")}) {
        const ReadResult r = open(name);
        ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
        ASSERT_EQ(r.picture.layers.size(), 3u);
        EXPECT_EQ(r.picture.layers[0].name, "Layer1");
        EXPECT_EQ(r.picture.layers[0].parent, -1);
        EXPECT_EQ(r.picture.layers[1].kind, DOODLEBOLD_LAYER_FOLDER);
        EXPECT_EQ(r.picture.layers[1].name, "Folder1");
        EXPECT_EQ(r.picture.layers[1].blend, blend);
        EXPECT_EQ(r.picture.layers[2].name, "Layer2");
        EXPECT_EQ(r.picture.layers[2].parent, 1);
    }
}

TEST(OpenSai2, EveryBlendMode) {
    const std::pair<const char*, const char*> modes[] = {
        {"multiply", "multiply"},     {"screen", "screen"},          {"overlay", "overlay"},         {"shade", "deepen"},
        {"shine", "brighten"},        {"shade-shine", "deepenBrighten"}, {"burn", "burn"},          {"dodge", "dodge"},
        {"burn-dodge", "burnDodge"},  {"soft-light", "softLight"},   {"hard-light", "hardLight"},    {"pin-light", "pinLight"},
        {"hard-mix", "hardMix"},      {"darken", "darken"},          {"lighten", "lighten"},         {"darken-color", "darkerColor"},
        {"lighten-color", "lighterColor"}, {"difference", "difference"}, {"exclude", "exclude"},     {"subtract", "subtract"},
        {"divide", "divide"},         {"hue", "hue"},                {"saturation", "saturation"},   {"color", "color"},
        {"luminosity", "luminosity"},
    };
    for (const auto& [file, key] : modes) {
        const ReadResult r = open(std::string("blend-") + file + ".sai2");
        ASSERT_EQ(r.code, DOODLEBOLD_OK) << file;
        EXPECT_EQ(r.picture.layers[1].blend, key) << file;
        EXPECT_TRUE(r.notes.empty()) << file;
    }
}

// "The 8 Special Blending Modes" ([TS] in SAI2's list), each saved in SAI2 with its Options preference on.
TEST(OpenSai2, SpecialBlendModes) {
    const std::pair<const char*, const char*> modes[] = {
        {"linear-burn", "linearBurn"}, {"linear-dodge", "linearDodge"}, {"linear-light", "linearLight"},
        {"color-burn", "colorBurn"},   {"color-dodge", "colorDodge"},   {"vivid-light", "vividLight"},
        {"hard-mix-ts", "hardMixShape"}, {"difference-ts", "differenceShape"},
    };
    for (const auto& [file, key] : modes) {
        const ReadResult r = open(std::string("blend-") + file + ".sai2");
        ASSERT_EQ(r.code, DOODLEBOLD_OK) << file;
        EXPECT_EQ(r.picture.layers[1].blend, key) << file;
        EXPECT_TRUE(r.notes.empty()) << file;
    }
}

TEST(OpenSai2, MaskOnAndOff) {
    const ReadResult on = open("mask.sai2"), off = open("mask-off.sai2");
    ASSERT_TRUE(on.picture.layers[0].hasMask);
    EXPECT_TRUE(on.picture.layers[0].maskEnabled);
    EXPECT_EQ(on.picture.layers[0].coverage(40, 40), 0);
    EXPECT_EQ(on.picture.layers[0].coverage(80, 40), 65535);
    ASSERT_TRUE(off.picture.layers[0].hasMask);
    EXPECT_FALSE(off.picture.layers[0].maskEnabled);
}

TEST(OpenSai2, MovedHalfOffTheCanvas) {
    const ReadResult r = open("moved.sai2");
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    EXPECT_EQ(r.picture.layers[0].at(0, 40)[3], 65535);
    EXPECT_EQ(r.picture.layers[0].at(31, 40)[3], 65535);
    EXPECT_EQ(r.picture.layers[0].at(32, 40)[3], 0);
}

TEST(OpenSai2, EmptyLayer) {
    const ReadResult r = open("empty.sai2");
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    ASSERT_EQ(r.picture.layers.size(), 1u);
    EXPECT_EQ(r.picture.layers[0].width, 0);
}

TEST(OpenSai2, Paper) {
    using Rgba = std::array<std::uint8_t, 4>;
    EXPECT_EQ(open("white.sai2").picture.background, (Rgba{255, 255, 255, 255}));
    EXPECT_EQ(open("black.sai2").picture.background, (Rgba{0, 0, 0, 255}));
    EXPECT_EQ(open("color-bg.sai2").picture.background, (Rgba{128, 128, 128, 255}));
    EXPECT_EQ(open("transparent-white.sai2").picture.background[3], 0);
}

TEST(OpenSai2, CanvasSizes) {
    EXPECT_EQ(open("large.sai2").picture.width, 1024);
    EXPECT_EQ(open("large.sai2").picture.height, 768);
    EXPECT_EQ(open("odd-size.sai2").picture.width, 250);
    EXPECT_EQ(open("odd-size.sai2").picture.height, 190);
}

TEST(OpenSai2, NestedFolders) {
    const ReadResult r = open("nested-folders.sai2");
    ASSERT_EQ(r.picture.layers.size(), 4u);
    EXPECT_EQ(r.picture.layers[1].name, "Folder1");
    EXPECT_EQ(r.picture.layers[2].name, "Folder2");
    EXPECT_EQ(r.picture.layers[2].parent, 1);
    EXPECT_EQ(r.picture.layers[3].parent, 2);
    EXPECT_EQ(open("folder-opacity.sai2").picture.layers[1].opacity, 50);
    EXPECT_FALSE(open("folder-hidden.sai2").picture.layers[1].visible);
}

TEST(OpenSai2, ResolutionFromANewCanvas) {
    const ReadResult r = open("new-canvas.sai2");
    ASSERT_EQ(r.code, DOODLEBOLD_OK);
    EXPECT_NEAR(r.picture.ppi, 350.0, 0.01);
    EXPECT_EQ(r.picture.width, 600);
}

// What Doodlebold can't keep is told to the user, naming the layer.
TEST(OpenSai2, WhatIsntKeptIsNamed) {
    const std::pair<const char*, const char*> files[] = {
        {"text.sai2", "\"Text1\""},           {"linework.sai2", "\"Linework1\""},     {"lock-alpha.sai2", "Preserve Opacity"},
        {"lock-pixels.sai2", "locks"},        {"lock-move.sai2", "locks"},             {"lock-all.sai2", "locks"},
        {"selection-source.sai2", "Selection Source"}, {"paper-texture.sai2", "Paper textures"}, {"effect-fringe.sai2", "Water Fringe"},
        {"effect-binary.sai2", "Binary Color"},          {"ruler-perspective.sai2", "\"Perspective Ruler1\""},
        {"ruler-grid.sai2", "\"Perspective Grid1\""},   {"ruler-symmetric.sai2", "\"Symmetric Ruler1\""},
    };
    for (const auto& [file, text] : files) {
        const ReadResult r = open(file);
        ASSERT_EQ(r.code, DOODLEBOLD_OK) << file;
        EXPECT_TRUE(hasNoteContaining(r, text)) << file;
        EXPECT_TRUE(hasNoteContaining(r, "\"")) << file << ": the note names the layer";
    }
    // Rulers and grids hold no picture: they are left out.
    for (const char* file : {"ruler-perspective.sai2", "ruler-grid.sai2", "ruler-symmetric.sai2"})
        EXPECT_EQ(open(file).picture.layers.size(), 1u) << file;
    // A text or linework layer keeps its place, empty.
    const ReadResult text = open("text.sai2");
    ASSERT_EQ(text.picture.layers.size(), 2u);
    EXPECT_EQ(text.picture.layers[1].name, "Text1");
    EXPECT_EQ(text.picture.layers[1].width, 0);
}

// A selection cut out and moved but not yet dropped ("lflo" and its "fpix") opens laid onto its layer, as SAI2 shows it.
TEST(OpenSai2, FloatingSelectionIsLaidOn) {
    const ReadResult r = open("floating.sai2");
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    ASSERT_EQ(r.picture.layers.size(), 1u);
    EXPECT_EQ(r.picture.layers[0].at(140, 100)[3], 65535) << "the moved piece";
    EXPECT_EQ(r.picture.layers[0].at(50, 50)[3], 0) << "the hole it was cut from";
    EXPECT_TRUE(r.notes.empty());
}

TEST(OpenSai2, NotSai2) {
    EXPECT_EQ(Plugin().read(readBytes(fixture("gradient-x.sai")), Plugin::kSai2).code, DOODLEBOLD_ERROR_NOT_THIS_FORMAT);
    EXPECT_EQ(Plugin().read({}, Plugin::kSai2).code, DOODLEBOLD_ERROR_NOT_THIS_FORMAT);
}

// Damaged copies of small files, where most bytes are the header, the table of parts and the layer descriptions: an error
// code or a picture, never a crash; and every truncation refused or opened.
TEST(OpenSai2, DamagedFilesGiveAnErrorOrAPicture) {
    constexpr int kDamagedCopies = 600;
    Plugin plugin;
    std::mt19937 random(13);
    for (const char* name : {"folder.sai2", "mask.sai2", "moved.sai2", "empty.sai2"}) {
        const auto bytes = readBytes(laboratoryFixture(name));
        for (int copy = 0; copy < kDamagedCopies; ++copy) {
            auto damaged = bytes;
            for (int c = 0; c < 1 + int(random() % 8); ++c)
                damaged[random() % damaged.size()] = static_cast<std::uint8_t>(random());
            const int code = plugin.read(damaged, Plugin::kSai2).code;
            EXPECT_TRUE(code >= DOODLEBOLD_OK && code <= DOODLEBOLD_ERROR_OUT_OF_MEMORY) << name << " copy " << copy;
        }
        for (std::size_t size = 0; size < bytes.size(); ++size) {
            const std::vector<std::uint8_t> cut(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size));
            const int code = plugin.read(cut, Plugin::kSai2).code;
            EXPECT_TRUE(code >= DOODLEBOLD_OK && code <= DOODLEBOLD_ERROR_OUT_OF_MEMORY) << name << " cut at " << size;
        }
    }
}

}
