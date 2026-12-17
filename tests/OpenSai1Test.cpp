// Opening the SAI 1.1.0 files of libsai's samples through the plugin's read(), compared with SAI's own PNG exports.
#include "FakeHost.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <stb_image.h>

namespace sai_test {

namespace {

constexpr int kWiden8To16 = 257;

struct Png {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};

Png loadPng(const std::string& name) {
    Png png;
    int channels = 0;
    stbi_uc* data = stbi_load(fixture(name).string().c_str(), &png.width, &png.height, &channels, 4);
    if (data) {
        png.rgba.assign(data, data + std::size_t(png.width) * std::size_t(png.height) * 4);
        stbi_image_free(data);
    }
    return png;
}

// The largest difference, in 8-bit steps, between a layer and a PNG, over the whole canvas.
int largestDifference(const Layer& layer, const Png& png) {
    int most = 0;
    for (int y = 0; y < png.height; ++y)
        for (int x = 0; x < png.width; ++x) {
            const auto px = layer.at(x, y);
            for (int c = 0; c < 4; ++c) {
                const int expected = png.rgba[(std::size_t(y) * std::size_t(png.width) + std::size_t(x)) * 4 + std::size_t(c)] * kWiden8To16;
                most = std::max(most, std::abs(px[std::size_t(c)] - expected) / kWiden8To16);
            }
        }
    return most;
}

bool hasNoteContaining(const ReadResult& r, const std::string& text) {
    return std::any_of(r.notes.begin(), r.notes.end(), [&](const std::string& n) { return n.find(text) != std::string::npos; });
}

}

TEST(OpenSai1, DescribesTheFormat) {
    Plugin plugin;
    EXPECT_EQ(plugin.description().format_count, 2u);
    EXPECT_STREQ(plugin.sai().extensions, "sai");
    EXPECT_NE(plugin.sai().read, nullptr);
    EXPECT_EQ(plugin.sai().write, nullptr) << "the plugin never writes SAI files";
    EXPECT_STREQ(plugin.format(Plugin::kSai2).extensions, "sai2");
    EXPECT_NE(plugin.format(Plugin::kSai2).read, nullptr);
    EXPECT_EQ(plugin.format(Plugin::kSai2).write, nullptr);
    // What Options > Plugins shows, and no filters.
    ASSERT_GE(plugin.description().struct_size, sizeof(doodlebold_plugin));
    ASSERT_NE(plugin.description().description, nullptr);
    EXPECT_NE(std::string(plugin.description().description).find("read only"), std::string::npos);
    EXPECT_STREQ(plugin.description().source_url, "https://github.com/doodlebold/doodleboldSAIPlugin");
    EXPECT_EQ(plugin.description().filter_count, 0u);
}

TEST(OpenSai1, RecognizesSaiFilesByTheirFirstPage) {
    Plugin plugin;
    const auto bytes = readBytes(fixture("gradient-x.sai"));
    EXPECT_EQ(plugin.sai().recognizes(bytes.data(), 4096), 1);
    EXPECT_EQ(plugin.sai().recognizes(bytes.data(), 100), 0);
    const auto png = readBytes(fixture("gradient-x.png"));
    std::vector<std::uint8_t> notSai(png.begin(), png.end());
    notSai.resize(4096);
    EXPECT_EQ(plugin.sai().recognizes(notSai.data(), notSai.size()), 0);
}

TEST(OpenSai1, GradientMatchesSaisExportToTheBit) {
    Plugin plugin;
    const ReadResult r = plugin.read(readBytes(fixture("gradient-x.sai")));
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    EXPECT_EQ(r.picture.width, 256);
    EXPECT_EQ(r.picture.height, 256);
    EXPECT_DOUBLE_EQ(r.picture.ppi, 72.0);
    ASSERT_EQ(r.picture.layers.size(), 1u);
    const Layer& l = r.picture.layers[0];
    EXPECT_EQ(l.name, "Layer1");
    EXPECT_EQ(l.blend, "normal");
    EXPECT_EQ(l.opacity, 100);
    EXPECT_TRUE(l.visible);
    EXPECT_EQ(largestDifference(l, loadPng("gradient-x.png")), 0);
    EXPECT_TRUE(r.notes.empty());
}

TEST(OpenSai1, RedLayerMatchesSaisExportToTheBit) {
    Plugin plugin;
    const ReadResult r = plugin.read(readBytes(fixture("512-red.sai")));
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    ASSERT_EQ(r.picture.layers.size(), 1u);
    EXPECT_EQ(largestDifference(r.picture.layers[0], loadPng("512-red.png")), 0);
}

TEST(OpenSai1, FolderComesBeforeTheLayersInIt) {
    Plugin plugin;
    const ReadResult r = plugin.read(readBytes(fixture("512-100-layer-folder.sai")));
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    ASSERT_EQ(r.picture.layers.size(), 101u);
    EXPECT_EQ(r.picture.layers[0].kind, DOODLEBOLD_LAYER_FOLDER);
    EXPECT_EQ(r.picture.layers[0].name, "Set1");
    for (std::size_t i = 1; i < r.picture.layers.size(); ++i) {
        EXPECT_EQ(r.picture.layers[i].parent, 0);
        EXPECT_EQ(r.picture.layers[i].kind, DOODLEBOLD_LAYER_PIXELS);
        EXPECT_EQ(r.picture.layers[i].width, 0) << "an empty layer";
    }
}

TEST(OpenSai1, BlendModesMapToDoodleboldKeys) {
    Plugin plugin;
    const ReadResult r = plugin.read(readBytes(fixture("gradient-x-all-blend-modes.sai")));
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    std::vector<std::string> blends;
    for (const Layer& l : r.picture.layers)
        blends.push_back(l.blend);
    const std::vector<std::string> expected = {"normal", "multiply", "screen", "overlay", "brighten", "deepen", "deepenBrighten", "normal"};
    EXPECT_EQ(blends, expected);
    EXPECT_EQ(r.picture.layers.back().name, "Blend-Binary Color");
    EXPECT_TRUE(hasNoteContaining(r, "Binary Color"));
    EXPECT_TRUE(hasNoteContaining(r, "\"Blend-Binary Color\"")) << "the note names the layer";
}

// The layer is opaque red, so SAI's export shows the mask in its alpha.
TEST(OpenSai1, MaskMatchesSaisExportWithinOneStep) {
    Plugin plugin;
    const ReadResult r = plugin.read(readBytes(fixture("512-red-masked.sai")));
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    ASSERT_EQ(r.picture.layers.size(), 1u);
    const Layer& l = r.picture.layers[0];
    ASSERT_TRUE(l.hasMask);
    EXPECT_TRUE(l.maskEnabled);
    const Png png = loadPng("512-red-masked.png");
    int most = 0;
    for (int y = 0; y < png.height; ++y)
        for (int x = 0; x < png.width; ++x) {
            const auto shown = static_cast<int>((std::int64_t{l.at(x, y)[3]} * l.coverage(x, y) + UINT16_MAX / 2) / UINT16_MAX);
            const int expected = png.rgba[(std::size_t(y) * std::size_t(png.width) + std::size_t(x)) * 4 + 3] * kWiden8To16;
            most = std::max(most, std::abs(shown - expected));
        }
    EXPECT_LE(most, kWiden8To16);
    EXPECT_TRUE(r.notes.empty());
}

// Doodlebold refuses a file that gives no layers, so linework opens as an empty layer in its place.
TEST(OpenSai1, LineworkOpensEmptyWithANote) {
    Plugin plugin;
    const ReadResult r = plugin.read(readBytes(fixture("512-vector-red-x.sai")));
    ASSERT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    ASSERT_EQ(r.picture.layers.size(), 1u);
    EXPECT_EQ(r.picture.layers[0].name, "Linework1");
    EXPECT_EQ(r.picture.layers[0].width, 0);
    EXPECT_TRUE(hasNoteContaining(r, "Linework"));
    EXPECT_TRUE(hasNoteContaining(r, "\"Linework1\"")) << "the note names the layer";
}

TEST(OpenSai1, OtherFilesAreNotThisFormat) {
    Plugin plugin;
    EXPECT_EQ(plugin.read(readBytes(fixture("gradient-x.png"))).code, DOODLEBOLD_ERROR_NOT_THIS_FORMAT);
    EXPECT_EQ(plugin.read({}).code, DOODLEBOLD_ERROR_NOT_THIS_FORMAT);
}

}
