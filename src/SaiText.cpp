#include "SaiText.h"

namespace sai_plugin {

namespace {

constexpr unsigned char kAsciiEnd = 0x80;
// A byte that continues a UTF-8 character: 10xxxxxx.
constexpr unsigned char kContinuationMask = 0xC0;
constexpr unsigned char kContinuation = 0x80;

bool isContinuation(unsigned char byte) {
    return (byte & kContinuationMask) == kContinuation;
}

// How many continuation bytes follow a UTF-8 lead byte; -1 for a byte that can't lead. The ranges (C2–DF two bytes, E0–EF
// three, F0–F4 four) are RFC 3629's; overlong and surrogate forms inside them aren't looked for, Doodlebold's own UTF-8
// decoding replaces those.
struct LeadRange {
    unsigned char first, last;
    int continuations;
};
constexpr LeadRange kLeadRanges[] = {{0xC2, 0xDF, 1}, {0xE0, 0xEF, 2}, {0xF0, 0xF4, 3}};

int continuationsAfter(unsigned char lead) {
    if (lead < kAsciiEnd)
        return 0;
    for (const LeadRange& range : kLeadRanges)
        if (lead >= range.first && lead <= range.last)
            return range.continuations;
    return -1;
}

bool validUtf8(const std::string& text) {
    for (std::size_t i = 0; i < text.size();) {
        const int more = continuationsAfter(static_cast<unsigned char>(text[i]));
        if (more < 0 || i + std::size_t(more) >= text.size())
            return false;
        for (int k = 1; k <= more; ++k)
            if (!isContinuation(static_cast<unsigned char>(text[i + std::size_t(k)])))
                return false;
        i += std::size_t(more) + 1;
    }
    return true;
}

}

bool makeUtf8(std::string& text) {
    if (validUtf8(text))
        return true;
    for (char& c : text)
        if (static_cast<unsigned char>(c) >= kAsciiEnd)
            c = '?';
    return false;
}

namespace {

constexpr char32_t kReplacement = 0xFFFD;
constexpr char32_t kHighSurrogateFirst = 0xD800, kLowSurrogateFirst = 0xDC00, kSurrogateEnd = 0xE000;
constexpr char32_t kSurrogateBits = 10, kSupplementaryFirst = 0x10000;
constexpr char32_t kOneByteEnd = 0x80, kTwoBytesEnd = 0x800, kThreeBytesEnd = 0x10000;
constexpr unsigned kSixBits = 0x3F;
constexpr int kContinuationBits = 6;  // a continuation byte carries six bits
constexpr unsigned char kTwoByteLead = 0xC0, kThreeByteLead = 0xE0, kFourByteLead = 0xF0;

void appendUtf8(std::string& out, char32_t c) {
    const auto continuation = [](char32_t bits) { return static_cast<char>(kContinuation | (bits & kSixBits)); };
    if (c < kOneByteEnd) {
        out += static_cast<char>(c);
    } else if (c < kTwoBytesEnd) {
        out += static_cast<char>(kTwoByteLead | (c >> kContinuationBits));
        out += continuation(c);
    } else if (c < kThreeBytesEnd) {
        out += static_cast<char>(kThreeByteLead | (c >> (2 * kContinuationBits)));
        out += continuation(c >> kContinuationBits);
        out += continuation(c);
    } else {
        out += static_cast<char>(kFourByteLead | (c >> (3 * kContinuationBits)));
        out += continuation(c >> (2 * kContinuationBits));
        out += continuation(c >> kContinuationBits);
        out += continuation(c);
    }
}

}

std::string utf16ToUtf8(const std::u16string& text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        char32_t c = text[i];
        if (c >= kHighSurrogateFirst && c < kSurrogateEnd) {
            const bool paired = c < kLowSurrogateFirst && i + 1 < text.size() && text[i + 1] >= kLowSurrogateFirst && text[i + 1] < kSurrogateEnd;
            c = paired ? kSupplementaryFirst + ((c - kHighSurrogateFirst) << kSurrogateBits) + (text[++i] - kLowSurrogateFirst) : kReplacement;
        }
        appendUtf8(out, c);
    }
    return out;
}

}
