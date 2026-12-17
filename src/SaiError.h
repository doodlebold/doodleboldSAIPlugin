#pragma once

// A reason a read or write stops, as one of the plugin API's error codes and a sentence for the user. Thrown inside the plugin
// and turned back into the code at the entry points (Plugin.cpp), so no exception ever crosses into the program.
#include <doodlebold/format_plugin.h>

#include <string>

namespace sai_plugin {

struct FormatError {
    int code;
    std::string text;
};

[[noreturn]] inline void fail(int code, std::string text) {
    throw FormatError{code, std::move(text)};
}

}
