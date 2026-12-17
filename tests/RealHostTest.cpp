// The plugin in Doodlebold's own plugin host, doodlebold-plugin-host, built unchanged from a Doodlebold checkout
// (DOODLEBOLD_SOURCE_DIR): started as Doodlebold starts it on Linux (a socket pair on its standard input and output, the
// plugin's path and a memory limit as its arguments), so it runs under its seccomp filter and address-space limit, and
// spoken to with Doodlebold's protocol (PluginHostProtocol.h).
#include "FakeHost.h"
#include "SaiNumbers.h"
#include "Sai2Format.h"
#include "SaiPages.h"
#include "SaiRaster.h"
#include "SaiVfs.h"

#include <gtest/gtest.h>

#include "plugin_host/PluginHostProtocol.h"

#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string>

namespace sai_test {

namespace pp = doodlebold::plugin_host;

namespace {

constexpr std::uint64_t kMiB = 1u << 20;
// A generous memory limit, and a tight one: the helper's whole address space, its libraries included.
constexpr std::uint64_t kRoomyMemory = 4096 * kMiB;
constexpr std::uint64_t kTightMemory = 192 * kMiB;

class Helper {
public:
    explicit Helper(std::uint64_t memoryBytes) {
        int pair[2];
        if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, pair) != 0)
            throw std::runtime_error("no socket pair");
        const std::string memory = std::to_string(memoryBytes);
        m_pid = fork();
        if (m_pid == 0) {
            dup2(pair[1], 0);
            dup2(pair[1], 1);
            const int null = open("/dev/null", O_WRONLY);
            dup2(null, 2);
            char* const argv[] = {const_cast<char*>(DOODLEBOLD_PLUGIN_HOST), const_cast<char*>(SAI_PLUGIN_PATH), const_cast<char*>(memory.c_str()),
                                  nullptr};
            execv(argv[0], argv);
            _exit(127);
        }
        close(pair[1]);
        m_socket = pair[0];
    }

    ~Helper() {
        if (m_socket >= 0) {
            close(m_socket);
            waitpid(m_pid, nullptr, 0);
        }
    }

    // Asks the helper to quit and returns how it ended: its exit code, or 128 + the signal that ended it.
    int quit() {
        send(pp::Message::Quit, pp::Bytes());
        close(m_socket);
        m_socket = -1;
        int status = 0;
        waitpid(m_pid, &status, 0);
        return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
    }

    // A line of the helper's /proc status or limits, such as "Seccomp:" (2: a filter is on) or "Max address space".
    std::string procLine(const char* file, const std::string& starts) const {
        std::ifstream in("/proc/" + std::to_string(m_pid) + "/" + file);
        for (std::string line; std::getline(in, line);)
            if (line.rfind(starts, 0) == 0)
                return line;
        return {};
    }

    void send(pp::Message type, const pp::Bytes& body) {
        const pp::Header h{static_cast<std::uint32_t>(type), body.data().size()};
        writeAll(&h, sizeof h);
        writeAll(body.data().data(), body.data().size());
    }

    pp::Message receive(pp::Bytes& body) {
        pp::Header h{};
        readExact(&h, sizeof h);
        std::vector<std::uint8_t> data(static_cast<std::size_t>(h.length));
        readExact(data.data(), data.size());
        body = pp::Bytes(std::move(data));
        return static_cast<pp::Message>(h.type);
    }

    void reply(std::int32_t value) {
        pp::Bytes b;
        b.put(value);
        send(pp::Message::Reply, b);
    }

private:
    void writeAll(const void* data, std::size_t size) {
        const auto* p = static_cast<const char*>(data);
        while (size > 0) {
            const ssize_t put = ::send(m_socket, p, size, MSG_NOSIGNAL);
            if (put <= 0)
                throw std::runtime_error("the helper has gone");
            p += put, size -= std::size_t(put);
        }
    }
    void readExact(void* data, std::size_t size) {
        auto* p = static_cast<char*>(data);
        while (size > 0) {
            const ssize_t got = ::recv(m_socket, p, size, 0);
            if (got <= 0)
                throw std::runtime_error("the helper has gone");
            p += got, size -= std::size_t(got);
        }
    }

    pid_t m_pid = -1;
    int m_socket = -1;
};

// The plugin as the helper describes it to Doodlebold, as far as the tests look: its name, description and source link.
struct Described {
    std::string name, description, sourceUrl;
    std::uint32_t formats = 0;
};

Described describeFully(Helper& helper) {
    helper.send(pp::Message::Describe, pp::Bytes());
    pp::Bytes body;
    if (helper.receive(body) != pp::Message::Description)
        return {};
    body.get<std::uint32_t>();  // protocol
    body.get<std::uint32_t>();  // API version
    Described d;
    d.name = body.getText().value_or("");
    d.description = body.getText().value_or("");
    d.sourceUrl = body.getText().value_or("");
    d.formats = body.get<std::uint32_t>().value_or(0);
    return d;
}

std::string describe(Helper& helper) {
    helper.send(pp::Message::Describe, pp::Bytes());
    pp::Bytes body;
    const pp::Message type = helper.receive(body);
    if (type == pp::Message::Failed)
        return "failed: " + body.getText().value_or("");
    body.get<std::uint32_t>();  // protocol
    body.get<std::uint32_t>();  // API version
    return body.getText().value_or("");
}

// The bands of a layer's planes after AddLayer, into `layer`, until the empty band that ends them.
void receivePlanes(Helper& helper, Layer& layer) {
    layer.pixels.assign(std::size_t(layer.width) * std::size_t(layer.height) * 4, 0);
    for (;;) {
        pp::Bytes band;
        if (helper.receive(band) != pp::Message::LayerBand)
            throw std::runtime_error("expected a layer band");
        if (band.atEnd())
            return;
        const auto plane = band.get<std::uint8_t>();
        const auto first = band.get<std::uint32_t>(), rows = band.get<std::uint32_t>();
        if (*plane != static_cast<std::uint8_t>(pp::Plane::Pixels))
            continue;
        const std::size_t rowValues = std::size_t(layer.width) * 4;
        const std::uint8_t* values = band.getBytes(std::size_t(*rows) * rowValues * 2);
        std::memcpy(layer.pixels.data() + std::size_t(*first) * rowValues, values, std::size_t(*rows) * rowValues * 2);
    }
}

ReadResult readThroughHelper(Helper& helper, const std::vector<std::uint8_t>& file, std::uint32_t format = Plugin::kSai) {
    pp::Bytes ask;
    ask.put(format);
    ask.putBytes(file.data(), file.size());
    helper.send(pp::Message::Read, ask);
    ReadResult result;
    std::deque<std::string> texts;
    for (;;) {
        pp::Bytes body;
        switch (helper.receive(body)) {
        case pp::Message::SetCanvas:
            result.picture.width = *body.get<std::int32_t>();
            result.picture.height = *body.get<std::int32_t>();
            result.picture.ppi = *body.get<double>();
            helper.reply(1);
            break;
        case pp::Message::AddLayer: {
            doodlebold_layer l{};
            if (!pp::getLayer(body, l, texts))
                throw std::runtime_error("a broken layer");
            Layer layer;
            layer.kind = l.kind, layer.parent = l.parent, layer.name = l.name, layer.blend = l.blend_mode ? l.blend_mode : "normal";
            layer.opacity = l.opacity, layer.visible = l.visible, layer.clipping = l.clipping;
            layer.x = l.x, layer.y = l.y, layer.width = l.width, layer.height = l.height;
            receivePlanes(helper, layer);
            result.picture.layers.push_back(std::move(layer));
            helper.reply(static_cast<std::int32_t>(result.picture.layers.size() - 1));
            break;
        }
        case pp::Message::Note: result.notes.push_back(body.getText().value_or("")); break;
        case pp::Message::SetError: result.error = body.getText().value_or(""); break;
        case pp::Message::ReadDone: result.code = *body.get<std::int32_t>(); return result;
        default: throw std::runtime_error("an unexpected message");
        }
    }
}

void expectSamePicture(const Picture& a, const Picture& b) {
    EXPECT_EQ(a.width, b.width);
    EXPECT_EQ(a.height, b.height);
    ASSERT_EQ(a.layers.size(), b.layers.size());
    for (std::size_t i = 0; i < a.layers.size(); ++i) {
        EXPECT_EQ(a.layers[i].name, b.layers[i].name);
        EXPECT_EQ(a.layers[i].blend, b.layers[i].blend);
        EXPECT_EQ(a.layers[i].parent, b.layers[i].parent);
        EXPECT_EQ(a.layers[i].x, b.layers[i].x);
        EXPECT_EQ(a.layers[i].pixels, b.layers[i].pixels) << i;
    }
}

}

TEST(RealHost, OpensSampleFilesUnderItsRestrictions) {
    Plugin plugin;
    for (const char* name : {"gradient-x.sai", "gradient-x-all-blend-modes.sai", "512-100-layer-folder.sai", "512-red-masked.sai"}) {
        Helper helper(kRoomyMemory);
        ASSERT_EQ(describe(helper), "PaintTool SAI");
        const auto file = readBytes(fixture(name));
        const ReadResult there = readThroughHelper(helper, file);
        ASSERT_EQ(there.code, DOODLEBOLD_OK) << name << ": " << there.error;
        expectSamePicture(there.picture, plugin.read(file).picture);
        EXPECT_EQ(helper.quit(), 0) << name << ": the helper ended on its own";
    }
}

// Options > Plugins gets the plugin's description and source link through the helper.
TEST(RealHost, DescriptionReachesDoodlebold) {
    Helper helper(kRoomyMemory);
    const Described d = describeFully(helper);
    EXPECT_EQ(d.name, "PaintTool SAI");
    EXPECT_NE(d.description.find("read only"), std::string::npos);
    EXPECT_EQ(d.sourceUrl, "https://github.com/doodlebold/doodleboldSAIPlugin");
    EXPECT_EQ(d.formats, 2u);
    EXPECT_EQ(helper.quit(), 0);
}

TEST(RealHost, WorksWithinATightMemoryLimit) {
    Helper helper(kTightMemory);
    ASSERT_EQ(describe(helper), "PaintTool SAI");
    // The helper answered, so it has loaded the plugin and set its restrictions: both are in force.
    EXPECT_EQ(helper.procLine("status", "Seccomp:"), "Seccomp:\t2");
    EXPECT_NE(helper.procLine("limits", "Max address space").find(std::to_string(kTightMemory)), std::string::npos);
    const ReadResult r = readThroughHelper(helper, readBytes(fixture("512-100-layer-folder.sai")));
    EXPECT_EQ(r.code, DOODLEBOLD_OK) << r.error;
    EXPECT_EQ(r.picture.layers.size(), 101u);
    EXPECT_EQ(helper.quit(), 0);
}

}

namespace sai_test {

namespace {

// A sample whose "laytbl" claims far more layers than it holds, its checksums still right.
std::vector<std::uint8_t> withBrokenLayerTable() {
    PlainPages plain = decryptAll(readBytes(fixture("gradient-x.sai")));
    for (const sai_plugin::FolderEntry& entry : plain.pages[sai_plugin::kRootFolderPage].folder)
        if (sai_plugin::entryName(entry) == "laytbl")
            plain.pages[entry.firstPage].u32[0] = UINT32_MAX;
    return encryptAll(plain);
}

// A SAI2 file of a few kilobytes whose one layer, though empty, spans a canvas larger than kTightMemory holds: rows of
// tiles that are all "empty" records.
std::vector<std::uint8_t> hugeEmptyLayer() {
    using namespace sai_plugin;
    constexpr std::uint32_t kSide = 6000;
    constexpr std::uint32_t kTiles = (kSide + kTileSide - 1) / kTileSide;
    std::vector<std::uint8_t> layr(sizeof(Sai2Layer) + sizeof(std::uint32_t), 0);
    Sai2Layer f{};
    f.magic = bytesTag("layr"), f.id = 2, f.kind = bytesTag("norm"), f.blending = bytesTag("norm");
    f.tilesAcross = kTiles, f.tilesDown = kTiles, f.opacity = 100, f.visible = 1;
    std::memcpy(layr.data(), &f, sizeof f);
    std::vector<std::uint8_t> lpix = {'d', 'p', 'c', 'm'};
    // A row: kTiles empty tiles from column 0 ("ff 00", count − 1), then its end ("ff f" and the column after, mod 16).
    const std::uint8_t row[] = {0xFF, 0x00, std::uint8_t((kTiles - 1) & 0xFF), std::uint8_t((kTiles - 1) >> 8), 0xFF, std::uint8_t(0xF0 | (kTiles % 16))};
    for (std::uint32_t r = 0; r < kTiles; ++r)
        for (int b = 0; b < 4; ++b)
            lpix.push_back(std::uint8_t(sizeof row >> (8 * b)));
    for (std::uint32_t r = 0; r < kTiles; ++r)
        lpix.insert(lpix.end(), row, row + sizeof row);
    Sai2Header h{};
    std::memcpy(h.magic, kSai2Magic, kSai2MagicBytes);
    h.width = h.height = kSide, h.partCount = 2;
    std::vector<std::uint8_t> file(sizeof h + 2 * sizeof(Sai2Part));
    std::memcpy(file.data(), &h, sizeof h);
    const Sai2Part parts[2] = {{bytesTag("layr"), 2, file.size()}, {bytesTag("lpix"), 2, file.size() + layr.size()}};
    std::memcpy(file.data() + sizeof h, parts, sizeof parts);
    file.insert(file.end(), layr.begin(), layr.end());
    file.insert(file.end(), lpix.begin(), lpix.end());
    return file;
}

}

TEST(RealHost, ErrorsLeaveTheHelperWorking) {
    Helper helper(kRoomyMemory);
    ASSERT_EQ(describe(helper), "PaintTool SAI");
    EXPECT_EQ(readThroughHelper(helper, readBytes(fixture("gradient-x.png"))).code, DOODLEBOLD_ERROR_NOT_THIS_FORMAT);
    const ReadResult broken = readThroughHelper(helper, withBrokenLayerTable());
    EXPECT_EQ(broken.code, DOODLEBOLD_ERROR_CORRUPT);
    EXPECT_FALSE(broken.error.empty());
    EXPECT_EQ(readThroughHelper(helper, readBytes(fixture("gradient-x.sai"))).code, DOODLEBOLD_OK);
    EXPECT_EQ(helper.quit(), 0);
}

TEST(RealHost, RunningOutOfMemoryIsAnErrorNotACrash) {
    const auto file = hugeEmptyLayer();
    ASSERT_LT(file.size(), kTightMemory / 8) << "the file itself is small";
    Helper helper(kTightMemory);
    ASSERT_EQ(describe(helper), "PaintTool SAI");
    EXPECT_EQ(readThroughHelper(helper, file, Plugin::kSai2).code, DOODLEBOLD_ERROR_OUT_OF_MEMORY);
    EXPECT_EQ(readThroughHelper(helper, readBytes(fixture("gradient-x.sai"))).code, DOODLEBOLD_OK);
    EXPECT_EQ(helper.quit(), 0);
}

}

namespace sai_test {

// SAI2 files made in SAI2, opened inside the helper, against the same done in this process.
TEST(RealHost, OpensSai2UnderItsRestrictions) {
    Plugin plugin;
    Helper helper(kTightMemory);
    ASSERT_EQ(describe(helper), "PaintTool SAI");
    for (const char* name : {"folder.sai2", "mask.sai2", "large.sai2", "moved.sai2"}) {
        const auto file = readBytes(laboratoryFixture(name));
        const ReadResult there = readThroughHelper(helper, file, Plugin::kSai2);
        ASSERT_EQ(there.code, DOODLEBOLD_OK) << name << ": " << there.error;
        expectSamePicture(there.picture, plugin.read(file, Plugin::kSai2).picture);
    }
    EXPECT_EQ(readThroughHelper(helper, readBytes(fixture("gradient-x.sai")), Plugin::kSai2).code, DOODLEBOLD_ERROR_NOT_THIS_FORMAT);
    EXPECT_EQ(helper.quit(), 0);
}

}
