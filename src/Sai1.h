#pragma once

// PaintTool SAI v1 files (.sai): the plugin API's recognizes and read for them. read throws FormatError. The plugin never
// writes SAI files.
#include <doodlebold/format_plugin.h>

#include <cstddef>
#include <cstdint>

namespace sai_plugin {

int recognizesSai1(const std::uint8_t* data, std::size_t size);
int readSai1(const doodlebold_read_host& host);

}
