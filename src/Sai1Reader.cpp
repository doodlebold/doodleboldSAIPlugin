// Opening a SAI v1 file: its canvas, then each layer of "laytbl" bottom to top, as the plugin API's layers.
#include "Sai1.h"

#include "SaiBlendModes.h"
#include "SaiError.h"
#include "SaiLayerFile.h"
#include "SaiNotes.h"
#include "SaiNumbers.h"
#include "SaiRaster.h"
#include "SaiText.h"
#include "SaiVfs.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <string>

namespace sai_plugin {

namespace {

// SAI v1 keeps no background colour: the canvas opens transparent, as SAI's PNG export of it is.
constexpr std::uint8_t kTransparent[kChannels] = {0, 0, 0, 0};

struct Canvas {
    std::uint32_t width = 0, height = 0;
    double ppi = 0;
};

FolderEntry requireEntry(const std::vector<FolderEntry>& entries, const char* name) {
    const auto entry = findEntry(entries, name);
    if (!entry)
        fail(DOODLEBOLD_ERROR_CORRUPT, std::string("the file has no \"") + name + "\"");
    return *entry;
}

std::optional<FolderEntry> layerFile(const std::vector<FolderEntry>& folder, std::uint32_t id) {
    char name[kLayerFileNameBytes];
    std::snprintf(name, sizeof name, kLayerFileName, id);
    return findEntry(folder, name);
}

Canvas readCanvas(PageReader& pages, const FolderEntry& entry) {
    VfsFile file(pages, entry);
    Canvas canvas;
    file.skip(sizeof(std::uint32_t));  // always 16 in libsai's samples; its meaning isn't known
    canvas.width = file.read<std::uint32_t>();
    canvas.height = file.read<std::uint32_t>();
    while (file.left() >= 2 * sizeof(std::uint32_t)) {
        const auto name = file.read<std::uint32_t>();
        if (name == 0)
            break;
        const auto size = file.read<std::uint32_t>();
        if (size > file.left())
            fail(DOODLEBOLD_ERROR_CORRUPT, "the canvas's tags run past its end");
        if (name == tag("reso") && size >= sizeof(std::uint32_t)) {
            canvas.ppi = file.read<std::uint32_t>() / kFixedPointOne;
            file.skip(size - sizeof(std::uint32_t));
        } else {
            file.skip(size);
        }
    }
    return canvas;
}

std::vector<LayerTableEntry> readLayerTable(PageReader& pages, const FolderEntry& entry) {
    VfsFile file(pages, entry);
    const auto count = file.read<std::uint32_t>();
    if (count > file.left() / sizeof(LayerTableEntry))
        fail(DOODLEBOLD_ERROR_CORRUPT, "the layer list is longer than its file");
    std::vector<LayerTableEntry> layers(count);
    file.read(layers.data(), layers.size() * sizeof(LayerTableEntry));
    return layers;
}

// Where a layer's or mask's pixels lie: its tiles, and the canvas in its own pixel grid, cut to it (what Doodlebold would cut
// off is never decoded). Canvas x = grid x − left.
struct Grid {
    int tilesAcross, tilesDown;
    std::int64_t left, top;
    Rect keep;
};

Grid gridOf(const LayerHeader& header, const Canvas& canvas) {
    const LayerBounds& b = header.bounds;
    if (b.width % kTileSide != 0 || b.height % kTileSide != 0 || b.width > INT32_MAX || b.height > INT32_MAX)
        fail(DOODLEBOLD_ERROR_CORRUPT, "a layer's size isn't whole tiles");
    Grid g{static_cast<int>(b.width / kTileSide), static_cast<int>(b.height / kTileSide), std::int64_t{kLayerInset} - b.x,
           std::int64_t{kLayerInset} - b.y, {}};
    const auto clampX = [&](std::int64_t v) { return static_cast<int>(std::clamp<std::int64_t>(v, 0, b.width)); };
    const auto clampY = [&](std::int64_t v) { return static_cast<int>(std::clamp<std::int64_t>(v, 0, b.height)); };
    g.keep.x = clampX(g.left), g.keep.y = clampY(g.top);
    g.keep.width = clampX(g.left + canvas.width) - g.keep.x;
    g.keep.height = clampY(g.top + canvas.height) - g.keep.y;
    return g;
}

// A mask in "sublayers", found by the layer it belongs to ("plid").
struct MaskFile {
    FolderEntry entry;
    bool used = false;
    std::string name;
};

class Sai1Reader {
public:
    explicit Sai1Reader(const doodlebold_read_host& host) : m_host(host), m_pages({host.data, host.size}), m_notes(host) {}

    int read() {
        m_pages.checkPageCount();
        const std::vector<FolderEntry> root = folderEntries(m_pages, kRootFolderPage);
        m_canvas = readCanvas(m_pages, requireEntry(root, "canvas"));
        if (m_canvas.width > INT32_MAX || m_canvas.height > INT32_MAX ||
            !m_host.set_canvas(m_host.context, static_cast<std::int32_t>(m_canvas.width), static_cast<std::int32_t>(m_canvas.height), m_canvas.ppi, kTransparent))
            return DOODLEBOLD_ERROR_TOO_LARGE;
        findMasks(root);
        m_layerFiles = folderEntries(m_pages, requireEntry(root, "layers").firstPage);
        for (const LayerTableEntry& entry : readLayerTable(m_pages, requireEntry(root, "laytbl")))
            readLayer(entry.id);
        for (const auto& [layer, mask] : m_masks)
            if (!mask.used)
                m_notes.add("Masks whose layer isn't in the file were left out", mask.name);
        m_notes.send();
        return DOODLEBOLD_OK;
    }

private:
    void findMasks(const std::vector<FolderEntry>& root) {
        const auto table = findEntry(root, "subtbl");
        const auto folder = findEntry(root, "sublayers");
        if (!table || !folder)
            return;
        const std::vector<FolderEntry> files = folderEntries(m_pages, folder->firstPage);
        for (const LayerTableEntry& listed : readLayerTable(m_pages, *table)) {
            const auto entry = layerFile(files, listed.id);
            if (!entry) {
                m_notes.add("A mask the file lists is missing from it and was left out", "");
                continue;
            }
            VfsFile file(m_pages, *entry);
            const LayerHeader header = readLayerHeader(file);
            const LayerTags tags = readLayerTags(file);
            if (static_cast<LayerType>(header.type) == LayerType::Mask && tags.parentLayer != 0)
                m_masks[tags.parentLayer] = {*entry, false, displayName(tags.name)};
            else
                m_notes.add("Sub-layers of a kind this plugin doesn't know were left out", displayName(tags.name));
        }
    }

    void readLayer(std::uint32_t id) {
        const auto entry = layerFile(m_layerFiles, id);
        if (!entry) {
            m_notes.add("A layer the file lists is missing from it and was left out", "");
            return;
        }
        VfsFile file(m_pages, *entry);
        const LayerHeader header = readLayerHeader(file);
        const LayerTags tags = readLayerTags(file);
        switch (static_cast<LayerType>(header.type)) {
        case LayerType::Layer: addPixelLayer(file, header, tags); break;
        case LayerType::Set: addFolder(header, tags); break;
        case LayerType::Linework:
            m_notes.add("Linework (vector) layers can't be opened: they open empty, keeping their names and places", displayName(tags.name));
            addEmptyLayer(header, tags);
            break;
        default:
            m_notes.add("Layers of a kind this plugin doesn't know open empty, keeping their names and places", displayName(tags.name));
            addEmptyLayer(header, tags);
            break;
        }
    }

    // A layer's name as it opens: SAI keeps names in the Windows code page; what isn't UTF-8 shows as "?".
    std::string displayName(const std::string& stored) {
        std::string name = stored;
        if (!makeUtf8(name))
            m_notes.add("Layer names that aren't UTF-8 (SAI keeps them in the Windows code page) show their other letters as \"?\"", name);
        return name;
    }

    doodlebold_layer describe(const LayerHeader& header, const LayerTags& tags, bool folder, std::string& name) {
        doodlebold_layer l{};
        l.struct_size = sizeof l;
        l.kind = folder ? DOODLEBOLD_LAYER_FOLDER : DOODLEBOLD_LAYER_PIXELS;
        name = displayName(tags.name);
        l.parent = parentNumber(tags.parentFolder, name);
        l.name = name.c_str();
        l.blend_mode = blendKey(header.blending, folder, name);
        l.opacity = std::min<std::int32_t>(header.opacity, kMostOpacity);
        l.visible = header.visible ? 1 : 0;
        l.clipping = header.clipping ? 1 : 0;
        if (header.preserveOpacity)
            m_notes.add("\"Preserve Opacity\" isn't kept", name);
        if (tags.hasTexture)
            m_notes.add("Layer textures aren't kept", name);
        if (tags.hasFringe)
            m_notes.add("Watercolour edges aren't kept", name);
        return l;
    }

    const char* blendKey(std::uint32_t mode, bool folder, const std::string& name) {
        const char* key = doodleboldBlendKey(mode);
        if (!key) {
            m_notes.add("Blend modes Doodlebold hasn't got (such as Binary Color) were opened as Normal", name);
            return "normal";
        }
        return !folder && std::string_view(key) == "passThrough" ? "normal" : key;
    }

    std::int32_t parentNumber(std::uint32_t folderId, const std::string& name) {
        if (folderId == 0)
            return -1;
        if (const auto found = m_folders.find(folderId); found != m_folders.end())
            return found->second;
        m_notes.add("Layers whose folder couldn't be found were put at the top level", name);
        return -1;
    }

    void addFolder(const LayerHeader& header, const LayerTags& tags) {
        std::string name;
        const doodlebold_layer l = describe(header, tags, true, name);
        if (const auto mask = m_masks.find(header.id); mask != m_masks.end()) {
            mask->second.used = true;
            m_notes.add("Masks on folders aren't kept", name);
        }
        const std::int32_t number = m_host.add_layer(m_host.context, &l);
        if (number < 0)
            fail(DOODLEBOLD_ERROR_CORRUPT, "Doodlebold refused a folder");
        m_folders[header.id] = number;
    }

    // The mask of layer `id`, if it has one, onto `l`; `coverage` keeps its values.
    void attachMask(std::uint32_t id, doodlebold_layer& l, Plane& coverage) {
        const auto found = m_masks.find(id);
        if (found == m_masks.end())
            return;
        found->second.used = true;
        VfsFile file(m_pages, found->second.entry);
        const LayerHeader header = readLayerHeader(file);
        readLayerTags(file);
        const Grid grid = gridOf(header, m_canvas);
        coverage = readMaskRaster(file, grid.tilesAcross, grid.tilesDown, grid.keep);
        l.has_mask = 1;
        // SAI's mask has a visibility of its own, as every layer does: taken as whether the mask is switched on.
        l.mask_enabled = header.visible ? 1 : 0;
        l.mask_outside = 0;  // a mask's empty tiles hide the layer
        if (!coverage.rect.empty()) {
            l.mask_x = static_cast<std::int32_t>(coverage.rect.x - grid.left);
            l.mask_y = static_cast<std::int32_t>(coverage.rect.y - grid.top);
            l.mask_width = coverage.rect.width;
            l.mask_height = coverage.rect.height;
            l.mask = coverage.values.data();
            l.mask_stride = std::size_t(coverage.rect.width) * sizeof(std::uint16_t);
        }
    }

    // A layer whose pixels can't be read, kept as an empty one: Doodlebold refuses a file that gives no layers at all.
    void addEmptyLayer(const LayerHeader& header, const LayerTags& tags) {
        std::string name;
        const doodlebold_layer l = describe(header, tags, false, name);
        if (m_host.add_layer(m_host.context, &l) < 0)
            fail(DOODLEBOLD_ERROR_CORRUPT, "Doodlebold refused a layer");
    }

    void addPixelLayer(VfsFile& file, const LayerHeader& header, const LayerTags& tags) {
        const Grid grid = gridOf(header, m_canvas);
        const Plane pixels = readColourRaster(file, grid.tilesAcross, grid.tilesDown, grid.keep);
        std::string name;
        doodlebold_layer l = describe(header, tags, false, name);
        if (!pixels.rect.empty()) {
            l.x = static_cast<std::int32_t>(pixels.rect.x - grid.left);
            l.y = static_cast<std::int32_t>(pixels.rect.y - grid.top);
            l.width = pixels.rect.width;
            l.height = pixels.rect.height;
            l.pixels = pixels.values.data();
            l.stride = std::size_t(pixels.rect.width) * kChannels * sizeof(std::uint16_t);
        }
        Plane coverage;
        attachMask(header.id, l, coverage);
        if (m_host.add_layer(m_host.context, &l) < 0)
            fail(DOODLEBOLD_ERROR_CORRUPT, "Doodlebold refused a layer");
    }

    const doodlebold_read_host& m_host;
    PageReader m_pages;
    Notes m_notes;
    Canvas m_canvas;
    std::vector<FolderEntry> m_layerFiles;
    std::map<std::uint32_t, std::int32_t> m_folders;  // a folder's id in the file → its number from add_layer
    std::map<std::uint32_t, MaskFile> m_masks;        // a layer's id → its mask
};

}

int recognizesSai1(const std::uint8_t* data, std::size_t size) {
    return firstTableChecks({data, size}) ? 1 : 0;
}

int readSai1(const doodlebold_read_host& host) {
    return Sai1Reader(host).read();
}

}
