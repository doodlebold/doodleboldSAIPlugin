#include "SaiBlendModes.h"

#include "SaiFormat.h"

#include <span>

namespace sai_plugin {

namespace {

struct BlendPair {
    std::uint32_t sai;
    const char* doodlebold;
};

// SAI v1's modes. SAI calls 'add ', 'sub ' and 'adsb' Luminosity, Shade and Lumi & Shade; SAI2 stores its Shine, Shade and
// Shade/Shine under the same letters, and Doodlebold's Brighten, Deepen and Deepen/Brighten are those, by name. Not compared
// pixel for pixel with Doodlebold.
constexpr BlendPair kSai1[] = {
    {tag("pass"), "passThrough"}, {tag("norm"), "normal"},    {tag("mul "), "multiply"},       {tag("scrn"), "screen"},
    {tag("over"), "overlay"},     {tag("add "), "brighten"},  {tag("sub "), "deepen"},         {tag("adsb"), "deepenBrighten"},
};

// SAI2's modes, from samples SAI2 saved with each mode set in turn (the tag, then SAI2's name for it).
constexpr BlendPair kSai2[] = {
    {bytesTag("pass"), "passThrough"},    // Pass (folders)
    {bytesTag("norm"), "normal"},         // Normal
    {bytesTag("mult"), "multiply"},       // Multiply
    {bytesTag("scrn"), "screen"},         // Screen
    {bytesTag("over"), "overlay"},        // Overlay
    {bytesTag("sub "), "deepen"},         // Shade
    {bytesTag("add "), "brighten"},       // Shine
    {bytesTag("sbad"), "deepenBrighten"}, // Shade/Shine
    {bytesTag("burn"), "burn"},           // Burn
    {bytesTag("ddge"), "dodge"},          // Dodge
    {bytesTag("bndg"), "burnDodge"},      // Burn/Dodge
    {bytesTag("slit"), "softLight"},      // Soft Light
    {bytesTag("hlit"), "hardLight"},      // Hard Light
    {bytesTag("plit"), "pinLight"},       // Pin Light
    {bytesTag("ilit"), "hardMix"},        // Hard Mix
    {bytesTag("dark"), "darken"},         // Darken
    {bytesTag("litn"), "lighten"},        // Lighten
    {bytesTag("drkc"), "darkerColor"},    // Darken Color
    {bytesTag("litc"), "lighterColor"},   // Lighten Color
    {bytesTag("cdif"), "difference"},     // Difference
    {bytesTag("excl"), "exclude"},        // Exclude
    {bytesTag("fsub"), "subtract"},       // Subtract
    {bytesTag("fdiv"), "divide"},         // Divide
    {bytesTag("hue "), "hue"},            // Hue
    {bytesTag("sat "), "saturation"},     // Saturation
    {bytesTag("col "), "color"},          // Color
    {bytesTag("lum "), "luminosity"},     // Luminosity
    // "The 8 Special Blending Modes", listed only with Options › Preference › Layer's "Add 'The 8 Special Blending Modes'…" on.
    {bytesTag("lbrn"), "linearBurn"},      // [TS] Linear Burn
    {bytesTag("lddg"), "linearDodge"},     // [TS] Linear Dodge
    {bytesTag("llit"), "linearLight"},     // [TS] Linear Light
    {bytesTag("cbrn"), "colorBurn"},       // [TS] Color Burn
    {bytesTag("cddg"), "colorDodge"},      // [TS] Color Dodge
    {bytesTag("vlit"), "vividLight"},      // [TS] Vivid Light
    {bytesTag("hmix"), "hardMixShape"},    // [TS] Hard Mix
    {bytesTag("diff"), "differenceShape"}, // [TS] Difference
};

const char* keyFor(std::span<const BlendPair> pairs, std::uint32_t mode) {
    for (const BlendPair& pair : pairs)
        if (pair.sai == mode)
            return pair.doodlebold;
    return nullptr;
}

}

const char* doodleboldBlendKey(std::uint32_t saiMode) {
    return keyFor(kSai1, saiMode);
}

const char* doodleboldBlendKeySai2(std::uint32_t sai2Mode) {
    return keyFor(kSai2, sai2Mode);
}

}
