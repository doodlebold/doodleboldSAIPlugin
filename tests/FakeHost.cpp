#include "FakeHost.h"

#include <cstring>
#include <fstream>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace sai_test {

std::array<std::uint16_t, 4> Layer::at(int cx, int cy) const {
    const int lx = cx - x, ly = cy - y;
    if (lx < 0 || ly < 0 || lx >= width || ly >= height)
        return {0, 0, 0, 0};
    const std::uint16_t* p = pixels.data() + (std::size_t(ly) * std::size_t(width) + std::size_t(lx)) * 4;
    return {p[0], p[1], p[2], p[3]};
}

std::uint16_t Layer::coverage(int cx, int cy) const {
    if (!hasMask)
        return UINT16_MAX;
    const int mx = cx - maskX, my = cy - maskY;
    if (mx < 0 || my < 0 || mx >= maskWidth || my >= maskHeight)
        return maskOutside;
    return mask[std::size_t(my) * std::size_t(maskWidth) + std::size_t(mx)];
}

std::vector<std::uint8_t> readBytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("can't read " + path.string());
    return {std::istreambuf_iterator<char>(in), {}};
}

std::filesystem::path fixture(const std::string& name) {
    return std::filesystem::path(SAI_FIXTURES) / name;
}

std::filesystem::path laboratoryFixture(const std::string& name) {
    return std::filesystem::path(SAI_LAB_FIXTURES) / name;
}

Plugin::Plugin() {
#ifdef _WIN32
    m_library = LoadLibraryA(SAI_PLUGIN_PATH);
    const auto entry = m_library ? reinterpret_cast<doodlebold_plugin_entry_fn>(
                                       reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(m_library), DOODLEBOLD_PLUGIN_ENTRY)))
                                 : nullptr;
#else
    m_library = dlopen(SAI_PLUGIN_PATH, RTLD_NOW | RTLD_LOCAL);
    const auto entry = m_library ? reinterpret_cast<doodlebold_plugin_entry_fn>(dlsym(m_library, DOODLEBOLD_PLUGIN_ENTRY)) : nullptr;
#endif
    if (!entry)
        throw std::runtime_error("the plugin can't be loaded from " SAI_PLUGIN_PATH);
    m_plugin = entry(DOODLEBOLD_PLUGIN_API_VERSION);
    if (!m_plugin)
        throw std::runtime_error("the plugin declined");
}

Plugin::~Plugin() {
#ifdef _WIN32
    FreeLibrary(static_cast<HMODULE>(m_library));
#else
    dlclose(m_library);
#endif
}

namespace {

// The widest or tallest canvas the stand-in takes, for Doodlebold's own limit: it keeps a damaged file's size from asking
// the tests for gigabytes.
constexpr std::int32_t kLargestSide = 16384;

struct ReadContext {
    ReadResult result;
    bool canvasSet = false;
};

ReadContext& readContext(void* context) {
    return *static_cast<ReadContext*>(context);
}

int setCanvas(void* context, std::int32_t width, std::int32_t height, double ppi, const std::uint8_t background[4]) {
    ReadContext& c = readContext(context);
    if (c.canvasSet || width < 1 || height < 1 || width > kLargestSide || height > kLargestSide)
        return 0;
    c.canvasSet = true;
    c.result.picture.width = width, c.result.picture.height = height, c.result.picture.ppi = ppi;
    std::copy(background, background + 4, c.result.picture.background.begin());
    return 1;
}

std::vector<std::uint16_t> copyPlane(const std::uint16_t* data, std::size_t stride, int width, int height, int channels) {
    std::vector<std::uint16_t> out(std::size_t(width) * std::size_t(height) * std::size_t(channels));
    for (int y = 0; y < height; ++y)
        std::memcpy(out.data() + std::size_t(y) * std::size_t(width) * std::size_t(channels),
                    reinterpret_cast<const std::uint8_t*>(data) + std::size_t(y) * stride, std::size_t(width) * std::size_t(channels) * 2);
    return out;
}

std::int32_t addLayer(void* context, const doodlebold_layer* l) {
    ReadContext& c = readContext(context);
    auto& layers = c.result.picture.layers;
    if (!c.canvasSet || l->struct_size < sizeof(doodlebold_layer) || l->parent >= static_cast<std::int32_t>(layers.size()) ||
        (l->parent >= 0 && layers[std::size_t(l->parent)].kind != DOODLEBOLD_LAYER_FOLDER))
        return -1;
    Layer layer;
    layer.kind = l->kind, layer.parent = l->parent;
    layer.name = l->name ? l->name : "";
    layer.blend = l->blend_mode ? l->blend_mode : "normal";
    layer.opacity = l->opacity, layer.visible = l->visible != 0, layer.clipping = l->clipping != 0;
    layer.x = l->x, layer.y = l->y, layer.width = l->width, layer.height = l->height;
    if (l->width > 0 && l->height > 0)
        layer.pixels = copyPlane(l->pixels, l->stride, l->width, l->height, 4);
    layer.hasMask = l->has_mask != 0, layer.maskEnabled = l->mask_enabled != 0, layer.maskOutside = l->mask_outside;
    layer.maskX = l->mask_x, layer.maskY = l->mask_y, layer.maskWidth = l->mask_width, layer.maskHeight = l->mask_height;
    if (l->has_mask && l->mask_width > 0 && l->mask_height > 0)
        layer.mask = copyPlane(l->mask, l->mask_stride, l->mask_width, l->mask_height, 1);
    layers.push_back(std::move(layer));
    return static_cast<std::int32_t>(layers.size() - 1);
}

void note(void* context, const char* text) {
    readContext(context).result.notes.emplace_back(text);
}

void setReadError(void* context, const char* text) {
    readContext(context).result.error = text;
}

}

ReadResult Plugin::read(const std::vector<std::uint8_t>& bytes, Format f) const {
    ReadContext context;
    const doodlebold_read_host host{sizeof host, &context, bytes.data(), bytes.size(), setCanvas, addLayer, note, setReadError};
    context.result.code = format(f).read(&host);
    return std::move(context.result);
}

}
