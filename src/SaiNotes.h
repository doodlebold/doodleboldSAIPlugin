#pragma once

// What the user is told about a file once it is open: each kind of thing left out or changed once, with the names of the layers
// it happened to, as the plugin API's notes.
#include <doodlebold/format_plugin.h>

#include <string>
#include <utility>
#include <vector>

namespace sai_plugin {

class Notes {
public:
    explicit Notes(const doodlebold_read_host& host) : m_host(host) {}
    Notes(const Notes&) = delete;
    Notes& operator=(const Notes&) = delete;

    // `what` happened to layer `layer` ("" when the layer has no name the file gives).
    void add(const std::string& what, const std::string& layer) {
        for (auto& [said, layers] : m_notes)
            if (said == what) {
                layers.push_back(layer);
                return;
            }
        m_notes.push_back({what, {layer}});
    }

    // Sends the notes, each as "what: "name", "name"".
    void send() {
        for (const auto& [what, layers] : m_notes) {
            std::string text = what;
            std::string names;
            for (const std::string& layer : layers)
                if (!layer.empty())
                    names += (names.empty() ? "" : ", ") + ("\"" + layer + "\"");
            if (!names.empty())
                text += ": " + names;
            m_host.note(m_host.context, text.c_str());
        }
        m_notes.clear();
    }

private:
    const doodlebold_read_host& m_host;
    std::vector<std::pair<std::string, std::vector<std::string>>> m_notes;  // in the order they first happened
};

}
