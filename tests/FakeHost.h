#pragma once

// A stand-in for Doodlebold in the tests: loads the built plugin and calls its read() directly, keeping what the plugin gives
// in a plain picture.
#include <doodlebold/format_plugin.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace sai_test {

struct Layer {
    int kind = DOODLEBOLD_LAYER_PIXELS;
    int parent = -1;
    std::string name;
    std::string blend = "normal";
    int opacity = 100;
    bool visible = true;
    bool clipping = false;
    int x = 0, y = 0, width = 0, height = 0;
    std::vector<std::uint16_t> pixels;  // width * height * 4, straight RGBA
    bool hasMask = false, maskEnabled = true;
    int maskX = 0, maskY = 0, maskWidth = 0, maskHeight = 0;
    std::uint16_t maskOutside = 0;
    std::vector<std::uint16_t> mask;

    // The pixel at canvas position (cx, cy), transparent outside the layer's rectangle.
    std::array<std::uint16_t, 4> at(int cx, int cy) const;
    // The mask's coverage at canvas position (cx, cy); full where there is no mask.
    std::uint16_t coverage(int cx, int cy) const;
};

struct Picture {
    int width = 0, height = 0;
    double ppi = 0;
    std::array<std::uint8_t, 4> background = {};  // RGBA as set_canvas gave it; alpha 0: transparent
    std::vector<Layer> layers;
};

struct ReadResult {
    int code = -1;
    Picture picture;
    std::vector<std::string> notes;
    std::string error;
};

std::vector<std::uint8_t> readBytes(const std::filesystem::path& path);
std::filesystem::path fixture(const std::string& name);            // libsai's SAI v1 samples
std::filesystem::path laboratoryFixture(const std::string& name);  // the SAI2 samples made in SAI2 (fixtures/sai2-lab)

class Plugin {
public:
    Plugin();
    ~Plugin();
    const doodlebold_plugin& description() const { return *m_plugin; }
    // The plugin's formats, in the order it lists them.
    enum Format { kSai = 0, kSai2 = 1 };
    const doodlebold_format& format(Format f) const { return m_plugin->formats[f]; }
    const doodlebold_format& sai() const { return format(kSai); }

    ReadResult read(const std::vector<std::uint8_t>& bytes, Format f = kSai) const;

private:
    void* m_library = nullptr;
    const doodlebold_plugin* m_plugin = nullptr;
};

}
