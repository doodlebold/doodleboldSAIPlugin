#pragma once

// PaintTool SAI2 files (.sai2): the plugin API's recognizes and read for them. read throws FormatError. The plugin never writes
// SAI2 files.
#include <doodlebold/format_plugin.h>

#include <cstddef>
#include <cstdint>

namespace sai_plugin {

int recognizesSai2(const std::uint8_t* data, std::size_t size);
int readSai2(const doodlebold_read_host& host);

}
