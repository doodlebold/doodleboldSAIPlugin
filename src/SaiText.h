#pragma once

// Layer names: SAI v1 keeps bytes in the Windows code page it ran under, Doodlebold's plugin API takes and gives UTF-8.
#include <cstddef>
#include <string>

namespace sai_plugin {

// True when `text` is valid UTF-8. Otherwise replaces every byte above ASCII with '?' (without a code-page table the plugin
// can't know what they were: setlocale and iconv read files, which the plugin's sandbox forbids) and returns false.
bool makeUtf8(std::string& text);

// UTF-16 (SAI2's names) as UTF-8. An unpaired surrogate becomes U+FFFD.
std::string utf16ToUtf8(const std::u16string& text);

}
