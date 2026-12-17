#pragma once

// Normal blending of a picture's shown pixel layers, bottom to top, with their opacity, their folders' visibility and opacity,
// and their masks, over its paper (or transparency): RGBA, 0 to 1. Enough to compare with a flattened picture of files whose
// layers are all Normal and unclipped.
#include "FakeHost.h"

#include <algorithm>
#include <vector>

namespace sai_test {

inline constexpr double kMax16 = 65535.0;
inline constexpr double kMax8 = 255.0;

inline bool shown(const Picture& p, int i) {
    for (; i >= 0; i = p.layers[std::size_t(i)].parent)
        if (!p.layers[std::size_t(i)].visible)
            return false;
    return true;
}

inline double opacity(const Picture& p, int i) {
    double o = 1;
    for (; i >= 0; i = p.layers[std::size_t(i)].parent)
        o *= p.layers[std::size_t(i)].opacity / 100.0;
    return o;
}

// Normal blending of the shown pixel layers over the paper (or transparency), with masks: RGBA 0 to 1.
inline std::vector<double> composite(const Picture& p) {
    std::vector<double> out(std::size_t(p.width) * std::size_t(p.height) * 4, 0.0);
    for (std::size_t i = 0; i < out.size(); i += 4)
        for (int c = 0; c < 4; ++c)
            out[i + std::size_t(c)] = p.background[3] ? p.background[std::size_t(c)] / kMax8 : 0.0;
    for (std::size_t n = 0; n < p.layers.size(); ++n) {
        const Layer& l = p.layers[n];
        if (l.kind != DOODLEBOLD_LAYER_PIXELS || !shown(p, int(n)))
            continue;
        for (int y = std::max(0, l.y); y < std::min(p.height, l.y + l.height); ++y)
            for (int x = std::max(0, l.x); x < std::min(p.width, l.x + l.width); ++x) {
                const auto px = l.at(x, y);
                const double a = px[3] / kMax16 * opacity(p, int(n)) * (l.hasMask && l.maskEnabled ? l.coverage(x, y) / kMax16 : 1.0);
                double* d = &out[(std::size_t(y) * std::size_t(p.width) + std::size_t(x)) * 4];
                const double outA = a + d[3] * (1 - a);
                for (int c = 0; c < 3; ++c)
                    d[c] = outA > 0 ? (px[std::size_t(c)] / kMax16 * a + d[c] * d[3] * (1 - a)) / outA : 0;
                d[3] = outA;
            }
    }
    return out;
}


// Whether composite() can stand for the program's own picture: every layer Normal (folders Normal or Pass) and unclipped.
inline bool compositeApplies(const Picture& p) {
    return std::all_of(p.layers.begin(), p.layers.end(), [](const Layer& l) {
        return !l.clipping && (l.blend == "normal" || (l.kind == DOODLEBOLD_LAYER_FOLDER && l.blend == "passThrough"));
    });
}

}
