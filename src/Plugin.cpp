// The plugin's one exported function and its formats, which open only: the plugin never writes SAI files, so it can't damage
// one. Every call is caught here: no exception leaves the plugin.
#include "Sai1.h"
#include "Sai2.h"
#include "SaiError.h"

#include <doodlebold/format_plugin.h>

#include <new>

namespace sai_plugin {

namespace {

template <typename Host, typename Call> int guarded(const Host* host, Call call) {
    if (!host || host->struct_size < sizeof(Host))
        return DOODLEBOLD_ERROR_UNSUPPORTED;
    try {
        return call(*host);
    } catch (const FormatError& e) {
        if (!e.text.empty())
            host->set_error(host->context, e.text.c_str());
        return e.code;
    } catch (const std::bad_alloc&) {
        return DOODLEBOLD_ERROR_OUT_OF_MEMORY;
    } catch (...) {
        return DOODLEBOLD_ERROR_CORRUPT;
    }
}

int recognizeSai(const std::uint8_t* data, std::size_t size) {
    try {
        return recognizesSai1(data, size);
    } catch (...) {
        return 0;
    }
}

int recognizeSai2(const std::uint8_t* data, std::size_t size) {
    return recognizesSai2(data, size);
}

int readSai(const doodlebold_read_host* host) {
    return guarded(host, readSai1);
}

int readSai2Format(const doodlebold_read_host* host) {
    return guarded(host, readSai2);
}



const doodlebold_format kFormats[] = {
    {
        sizeof(doodlebold_format),
        "paint-tool-sai",
        "PaintTool SAI image",
        "sai",
        DOODLEBOLD_FORMAT_LAYERS | DOODLEBOLD_FORMAT_ALPHA,
        recognizeSai,
        readSai,
        nullptr,  // never written
    },
    {
        sizeof(doodlebold_format),
        "paint-tool-sai2",
        "PaintTool SAI2 image",
        "sai2",
        DOODLEBOLD_FORMAT_LAYERS | DOODLEBOLD_FORMAT_ALPHA,
        recognizeSai2,
        readSai2Format,
        nullptr,  // never written
    },
};

// What Options > Plugins shows about the plugin.
constexpr const char* kDescription =
    "Opens PaintTool SAI (.sai) and SAI2 (.sai2) files, read only: it never writes them. Layers, folders, masks, blend modes "
    "and layer settings open; linework and text layers open empty, rulers are left out, and a note names each layer that loses "
    "something.";
constexpr const char* kSourceUrl = "https://github.com/doodlebold/doodleboldSAIPlugin";

const doodlebold_plugin kPlugin = {
    sizeof(doodlebold_plugin),
    DOODLEBOLD_PLUGIN_API_VERSION,
    "PaintTool SAI",
    sizeof kFormats / sizeof kFormats[0],
    kFormats,
    kDescription,
    kSourceUrl,
    0,        // no filters
    nullptr,
};

}

}

extern "C" DOODLEBOLD_PLUGIN_EXPORT const doodlebold_plugin* doodlebold_plugin_entry(std::uint32_t program_api_version) {
    return program_api_version >= DOODLEBOLD_PLUGIN_API_VERSION ? &sai_plugin::kPlugin : nullptr;
}
