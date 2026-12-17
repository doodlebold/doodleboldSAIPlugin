// Opening a SAI2 file: its canvas and paper, then its layers ("layr", listed top to bottom, each folder before what is in it
// and its depth saying how deep it is), with their pixels ("lpix") and masks ("mpix"), as the plugin API's layers.
#include "Sai2.h"

#include "Sai2Format.h"
#include "Sai2Tiles.h"
#include "SaiBlendModes.h"
#include "SaiError.h"
#include "SaiFormat.h"
#include "SaiNotes.h"
#include "SaiNumbers.h"
#include "SaiText.h"

#include <algorithm>
#include <cstring>
#include <optional>
#include <set>
#include <string>

namespace sai_plugin {

namespace {

constexpr std::uint8_t kTransparent[kChannels] = {0, 0, 0, 0};
constexpr std::uint8_t kWhite[kChannels] = {255, 255, 255, 255};
constexpr std::uint8_t kBlack[kChannels] = {0, 0, 0, 255};

// The order of a SAI2 layer's channels.
enum Sai2Channel { kBlue = 0, kGreen = 1, kRed = 2, kAlpha = 3 };

// The deepest folders a file may nest: past this it is damaged (Doodlebold refuses deeper ones itself).
constexpr std::size_t kDeepestFolders = 255;

[[noreturn]] void corrupt(const char* what) {
    fail(DOODLEBOLD_ERROR_CORRUPT, what);
}

struct Part {
    std::uint32_t type;
    std::uint32_t layerId;
    std::span<const std::uint8_t> bytes;
};

// The header and the table of parts, every part checked to lie inside the file.
struct Sai2File {
    Sai2Header header;
    std::vector<Part> parts;

    std::optional<Part> find(const char (&type)[5], std::uint32_t layerId) const {
        for (const Part& p : parts)
            if (p.type == bytesTag(type) && p.layerId == layerId)
                return p;
        return std::nullopt;
    }
};

Sai2File readContainer(std::span<const std::uint8_t> data) {
    Sai2File file;
    if (data.size() < sizeof file.header || std::memcmp(data.data(), kSai2Magic, kSai2MagicBytes) != 0)
        fail(DOODLEBOLD_ERROR_NOT_THIS_FORMAT, "");
    std::memcpy(&file.header, data.data(), sizeof file.header);
    const std::size_t tableEnd = sizeof file.header + std::size_t{file.header.partCount} * sizeof(Sai2Part);
    if (tableEnd > data.size())
        fail(DOODLEBOLD_ERROR_TRUNCATED, "the file ends inside its table of parts");
    std::vector<Sai2Part> table(file.header.partCount);
    std::memcpy(table.data(), data.data() + sizeof file.header, table.size() * sizeof(Sai2Part));
    for (std::size_t i = 0; i < table.size(); ++i) {
        const std::uint64_t begin = table[i].offset;
        const std::uint64_t end = i + 1 < table.size() ? table[i + 1].offset : data.size();
        if (begin < tableEnd || end < begin || end > data.size())
            corrupt("a part of the file lies outside it");
        file.parts.push_back({table[i].type, table[i].layerId, data.subspan(std::size_t(begin), std::size_t(end - begin))});
    }
    return file;
}

// A "layr" part: its fixed fields, then tags until a 0 tag or its end.
struct Sai2LayerInfo {
    Sai2Layer fields;
    std::string name;
    std::optional<Sai2MaskLink> mask;  // "lmsk"
    bool texture = false;              // "ptex": a paper texture
    bool fringe = false;               // "frng": Water Fringe
    bool effect = false;               // "ceff" or "bton": an effect such as Binary Color or Bintone
    std::optional<Sai2Floating> floating;  // "lflo": a floating selection on the layer
    bool floatingOnMask = false;           // "mflo": a floating selection on its mask
};

std::string readName(std::span<const std::uint8_t> value) {
    std::uint16_t length = 0;
    if (value.size() < sizeof length)
        corrupt("a layer's name is too short");
    std::memcpy(&length, value.data(), sizeof length);
    if (std::size_t{length} * sizeof(char16_t) > value.size() - sizeof length)
        corrupt("a layer's name is longer than its tag");
    std::u16string text(length, u'\0');
    std::memcpy(text.data(), value.data() + sizeof length, std::size_t{length} * sizeof(char16_t));
    return utf16ToUtf8(text);
}

// What SAI2 shows after the stored name: the number itself, or a copy's number in brackets.
std::string shownNameNumber(std::uint32_t number) {
    if (number == 0)
        return {};
    if (number & kSai2CopyNumber)
        return "(" + std::to_string(number & ~kSai2CopyNumber) + ")";
    return std::to_string(number);
}

Sai2LayerInfo readLayerInfo(std::span<const std::uint8_t> part) {
    Sai2LayerInfo info{};
    if (part.size() < sizeof info.fields)
        corrupt("a layer's description is too short");
    std::memcpy(&info.fields, part.data(), sizeof info.fields);
    std::size_t at = sizeof info.fields;
    while (part.size() - at >= 2 * sizeof(std::uint32_t)) {
        std::uint32_t tag, size;
        std::memcpy(&tag, part.data() + at, sizeof tag);
        std::memcpy(&size, part.data() + at + sizeof tag, sizeof size);
        at += sizeof tag + sizeof size;
        if (tag == 0)
            break;
        if (size > part.size() - at)
            corrupt("a layer's tag runs past its description");
        const auto value = part.subspan(at, size);
        if (tag == bytesTag("name"))
            info.name = readName(value);
        else if (tag == bytesTag("lmsk") && size >= sizeof(Sai2MaskLink))
            std::memcpy(&info.mask.emplace(), value.data(), sizeof(Sai2MaskLink));
        else if (tag == bytesTag("ptex"))
            info.texture = true;
        else if (tag == bytesTag("frng"))
            info.fringe = true;
        else if (tag == bytesTag("ceff") || tag == bytesTag("bton"))
            info.effect = true;
        else if (tag == bytesTag("lflo") && size >= sizeof(Sai2Floating))
            std::memcpy(&info.floating.emplace(), value.data(), sizeof(Sai2Floating));
        else if (tag == bytesTag("mflo"))
            info.floatingOnMask = true;
        at += size;
    }
    info.name += shownNameNumber(info.fields.nameNumber);
    return info;
}

std::uint16_t widen(std::uint32_t stored) {
    return static_cast<std::uint16_t>((std::min(stored, kSai2Full) * kMax16 + kSai2Full / 2) / kSai2Full);
}

// Stored colour is premultiplied by alpha: a half-transparent red SAI2 saved holds red 0x2020 with alpha 0x2020.
void storedToStraight(const std::uint16_t* in, std::uint16_t* out) {
    const std::uint32_t alpha = std::min<std::uint32_t>(in[kAlpha], kSai2Full);
    out[kAlphaChannel] = widen(alpha);
    const auto straighten = [alpha](std::uint32_t c) {
        return alpha == 0 ? std::uint16_t{0} : static_cast<std::uint16_t>(std::min(kMax16, (c * kMax16 + alpha / 2) / alpha));
    };
    out[0] = straighten(in[kRed]);
    out[1] = straighten(in[kGreen]);
    out[2] = straighten(in[kBlue]);
}

Rect tileRect(std::int32_t x, std::int32_t y, std::uint32_t across, std::uint32_t down) {
    // A part never needs more tiles than the widest canvas has, nor to start further out; more is a damaged file.
    constexpr std::int32_t kMostTiles = INT32_MAX / kTileSide / 2;
    if (x > kMostTiles || x < -kMostTiles || y > kMostTiles || y < -kMostTiles || across > std::uint32_t(kMostTiles) ||
        down > std::uint32_t(kMostTiles))
        corrupt("a layer lies far outside the canvas");
    return {x, y, static_cast<int>(across), static_cast<int>(down)};
}

class Sai2Reader {
public:
    explicit Sai2Reader(const doodlebold_read_host& host) : m_host(host), m_file(readContainer({host.data, host.size})), m_notes(host) {}

    int read() {
        const Sai2Header& h = m_file.header;
        if (h.colourMode != kSai2ColourCanvas)
            fail(DOODLEBOLD_ERROR_UNSUPPORTED, "greyscale SAI2 canvases can't be opened yet");
        const double ppi = h.resolution / kFixedPointOne * kCentimetresPerInch;
        if (h.width > INT32_MAX || h.height > INT32_MAX ||
            !m_host.set_canvas(m_host.context, static_cast<std::int32_t>(h.width), static_cast<std::int32_t>(h.height), ppi, paper()))
            return DOODLEBOLD_ERROR_TOO_LARGE;
        for (const Part& p : m_file.parts)
            if (p.type == bytesTag("layr"))
                m_layers.push_back(readLayerInfo(p.bytes));
        addSiblings(0, m_layers.size(), 0, -1);
        if (m_added == 0)
            addEmptyLayer();
        for (const Sai2LayerInfo& layer : m_layers)
            if (h.selectionSource != 0 && layer.fields.id == h.selectionSource)
                m_notes.add("\"Selection Source\" isn't kept", layer.name);
        m_notes.send();
        return DOODLEBOLD_OK;
    }

private:
    int canvasWidth() const { return static_cast<int>(m_file.header.width); }
    int canvasHeight() const { return static_cast<int>(m_file.header.height); }

    const std::uint8_t* paper() {
        const std::uint8_t flags = m_file.header.backgroundFlags;
        if (!(flags & kSai2PaperShown))
            return kTransparent;
        switch (flags >> kSai2PaperKindShift) {
        case kPaperWhite: return kWhite;
        case kPaperBlack: return kBlack;
        case kPaperColour:
            m_paper[0] = m_file.header.background[kRed];
            m_paper[1] = m_file.header.background[kGreen];
            m_paper[2] = m_file.header.background[kBlue];
            m_paper[kAlphaChannel] = m_file.header.background[kAlpha];
            return m_paper;
        default: m_notes.add("The paper's colour isn't known: the canvas opens transparent", ""); return kTransparent;
        }
    }

    // The layers listed in [first, end) at `depth`, top to bottom, added bottom to top into folder `parent`: each folder's
    // own layers are the ones after it that are deeper.
    void addSiblings(std::size_t first, std::size_t end, std::size_t depth, std::int32_t parent) {
        if (depth > kDeepestFolders)
            corrupt("folders nest too deep");
        std::vector<std::pair<std::size_t, std::size_t>> siblings;  // each one's range: itself and what it holds
        for (std::size_t i = first; i < end;) {
            if (m_layers[i].fields.depth != depth)
                corrupt("a layer's depth doesn't fit the folders around it");
            std::size_t next = i + 1;
            while (next < end && m_layers[next].fields.depth > depth)
                ++next;
            siblings.emplace_back(i, next);
            i = next;
        }
        for (auto it = siblings.rbegin(); it != siblings.rend(); ++it) {
            const std::int32_t number = addLayer(m_layers[it->first], parent);
            if (it->second > it->first + 1 && number >= 0)
                addSiblings(it->first + 1, it->second, depth + 1, number);
        }
    }

    const char* blendKey(std::uint32_t mode, bool folder, const std::string& name) {
        const char* key = doodleboldBlendKeySai2(mode);
        if (!key) {
            m_notes.add("Blend modes this plugin doesn't know were opened as Normal", name);
            return "normal";
        }
        return !folder && std::string_view(key) == "passThrough" ? "normal" : key;
    }

    // SAI2's rulers and grids ("pers", "grid", "symm"): drawing guides kept in the layer list, holding no picture.
    static bool isRuler(std::uint32_t kind) {
        return kind == bytesTag("pers") || kind == bytesTag("grid") || kind == bytesTag("symm");
    }

    std::int32_t addLayer(const Sai2LayerInfo& info, std::int32_t parent) {
        const Sai2Layer& f = info.fields;
        const bool folder = f.kind == bytesTag("fold");
        if (isRuler(f.kind)) {
            m_notes.add("Rulers and perspective grids are drawing guides Doodlebold hasn't got; they were left out", info.name);
            return -1;
        }
        if (!folder && f.kind != bytesTag("norm"))
            m_notes.add("Text, linework and other layers this plugin can't draw keep no pixels in the file: they open empty, keeping their "
                        "names and places",
                        info.name);
        doodlebold_layer l{};
        l.struct_size = sizeof l;
        l.kind = folder ? DOODLEBOLD_LAYER_FOLDER : DOODLEBOLD_LAYER_PIXELS;
        l.parent = parent;
        l.name = info.name.c_str();
        l.blend_mode = blendKey(f.blending, folder, info.name);
        l.opacity = static_cast<std::int32_t>(std::min<std::uint32_t>(f.opacity, kMostOpacity));
        l.visible = f.visible ? 1 : 0;
        l.clipping = (f.flags & kSai2Clipping) ? 1 : 0;
        noteWhatIsntKept(info);

        Plane pixels;
        if (const auto part = m_file.find("lpix", f.id); part && !folder && f.kind == bytesTag("norm"))
            pixels = straightPixels(withFloating(info, readSai2Tiles(part->bytes, tileRect(f.tileX, f.tileY, f.tilesAcross, f.tilesDown), kChannels,
                                                                     canvasWidth(), canvasHeight())));
        if (!pixels.rect.empty()) {
            l.x = pixels.rect.x, l.y = pixels.rect.y, l.width = pixels.rect.width, l.height = pixels.rect.height;
            l.pixels = pixels.values.data();
            l.stride = std::size_t(pixels.rect.width) * kChannels * sizeof(std::uint16_t);
        }
        if (info.mask && !folder)
            attachMask(*info.mask, l, info.name);
        else if (info.mask)
            m_notes.add("Masks on folders aren't kept", info.name);
        const std::int32_t number = m_host.add_layer(m_host.context, &l);
        if (number < 0)
            fail(DOODLEBOLD_ERROR_CORRUPT, "Doodlebold refused a layer");
        ++m_added;
        return number;
    }

    // Doodlebold refuses a file that gives no layers: one whose layers were all left out opens with one empty layer.
    void addEmptyLayer() {
        doodlebold_layer l{};
        l.struct_size = sizeof l;
        l.kind = DOODLEBOLD_LAYER_PIXELS;
        l.parent = -1;
        l.opacity = kMostOpacity;
        l.visible = 1;
        if (m_host.add_layer(m_host.context, &l) < 0)
            fail(DOODLEBOLD_ERROR_CORRUPT, "Doodlebold refused a layer");
    }

    void noteWhatIsntKept(const Sai2LayerInfo& info) {
        if (info.fields.locks & kSai2LockTransparency)
            m_notes.add("The transparency lock (\"Preserve Opacity\") isn't kept", info.name);
        if (info.fields.locks & (kSai2LockPixels | kSai2LockMove | kSai2LockAll))
            m_notes.add("Layer locks aren't kept", info.name);
        if (info.texture)
            m_notes.add("Paper textures aren't kept, so these layers look a little different", info.name);
        if (info.fringe)
            m_notes.add("Water Fringe isn't kept, so these layers look a little different", info.name);
        if (info.effect)
            m_notes.add("Layer effects such as Binary Color aren't kept, so these layers look different", info.name);
    }

    // The layer's stored pixels with its floating selection laid over them, as SAI2 shows the layer (checked against SAI2's
    // export of floating.sai2): the floating pixels lie in their own tiles, and both are premultiplied, so "over" is
    // floating + layer × (1 − floating alpha).
    StoredPlane withFloating(const Sai2LayerInfo& info, StoredPlane layer) {
        if (info.floatingOnMask)
            m_notes.add("A floating selection on a mask was left out", info.name);
        if (!info.floating)
            return layer;
        const Sai2Floating& fl = *info.floating;
        const auto part = m_file.find("fpix", fl.id);
        if (!part) {
            m_notes.add("A floating selection missing from the file was left out", info.name);
            return layer;
        }
        const StoredPlane top = readSai2Tiles(part->bytes, tileRect(fl.tileX, fl.tileY, fl.tilesAcross, fl.tilesDown), kChannels, canvasWidth(), canvasHeight());
        if (top.rect.empty())
            return layer;
        const Rect both = layer.rect.empty() ? top.rect : unite(layer.rect, top.rect);
        StoredPlane out{both, static_cast<int>(kChannels), std::vector<std::uint16_t>(std::size_t(both.width) * std::size_t(both.height) * kChannels, 0)};
        copyInto(layer, out);
        for (int y = top.rect.y; y < top.rect.y + top.rect.height; ++y)
            for (int x = top.rect.x; x < top.rect.x + top.rect.width; ++x) {
                const std::uint16_t* f = at(top, x, y);
                std::uint16_t* d = at(out, x, y);
                const std::uint32_t keep = kSai2Full - std::min<std::uint32_t>(f[kAlpha], kSai2Full);
                for (std::size_t c = 0; c < kChannels; ++c)
                    d[c] = static_cast<std::uint16_t>(f[c] + (d[c] * keep + kSai2Full / 2) / kSai2Full);
            }
        return out;
    }

    static Rect unite(Rect a, Rect b) {
        const int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y);
        return {x0, y0, std::max(a.x + a.width, b.x + b.width) - x0, std::max(a.y + a.height, b.y + b.height) - y0};
    }

    static std::uint16_t* at(StoredPlane& p, int x, int y) {
        return &p.values[(std::size_t(y - p.rect.y) * std::size_t(p.rect.width) + std::size_t(x - p.rect.x)) * std::size_t(p.channels)];
    }
    static const std::uint16_t* at(const StoredPlane& p, int x, int y) {
        return &p.values[(std::size_t(y - p.rect.y) * std::size_t(p.rect.width) + std::size_t(x - p.rect.x)) * std::size_t(p.channels)];
    }

    static void copyInto(const StoredPlane& from, StoredPlane& to) {
        for (int y = from.rect.y; y < from.rect.y + from.rect.height; ++y)
            std::memcpy(at(to, from.rect.x, y), at(from, from.rect.x, y), std::size_t(from.rect.width) * kChannels * sizeof(std::uint16_t));
    }

    static Plane straightPixels(const StoredPlane& stored) {
        if (stored.rect.empty())
            return {};
        Plane out(stored.rect, kChannels);
        for (std::size_t i = 0; i < out.values.size(); i += kChannels)
            storedToStraight(&stored.values[i], &out.values[i]);
        return out;
    }

    // A mask lies in the tiles its link gives; outside them it hides the layer. Its values stay in m_mask until add_layer has
    // copied them.
    void attachMask(const Sai2MaskLink& link, doodlebold_layer& l, const std::string& name) {
        const auto part = m_file.find("mpix", link.maskId);
        if (!part) {
            m_notes.add("Masks missing from the file were left out", name);
            return;
        }
        const StoredPlane stored = readSai2Tiles(part->bytes, tileRect(link.tileX, link.tileY, link.tilesAcross, link.tilesDown), 1, canvasWidth(), canvasHeight());
        m_mask = Plane(stored.rect, 1);
        for (std::size_t i = 0; i < m_mask.values.size(); ++i)
            m_mask.values[i] = widen(stored.values[i]);
        l.has_mask = 1;
        l.mask_enabled = link.enabled ? 1 : 0;
        l.mask_outside = 0;
        l.mask_x = m_mask.rect.x, l.mask_y = m_mask.rect.y, l.mask_width = m_mask.rect.width, l.mask_height = m_mask.rect.height;
        l.mask = m_mask.values.data();
        l.mask_stride = std::size_t(m_mask.rect.width) * sizeof(std::uint16_t);
    }

    const doodlebold_read_host& m_host;
    Sai2File m_file;
    Notes m_notes;
    std::vector<Sai2LayerInfo> m_layers;  // top to bottom
    std::size_t m_added = 0;
    std::uint8_t m_paper[kChannels] = {};
    Plane m_mask;
};

}

int recognizesSai2(const std::uint8_t* data, std::size_t size) {
    return size >= kSai2MagicBytes && std::memcmp(data, kSai2Magic, kSai2MagicBytes) == 0 ? 1 : 0;
}

int readSai2(const doodlebold_read_host& host) {
    return Sai2Reader(host).read();
}

}
