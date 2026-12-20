#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <memory>
#include <new>

namespace BzSearch {
static const uint64_t NotFound = UINT64_MAX;
struct Exact {
    template<class Symbol> uint32_t operator()(Symbol value) const { return static_cast<uint32_t>(value); }
};
struct AsciiIgnoreCase {
    template<class Symbol> uint32_t operator()(Symbol value) const {
        uint32_t c = static_cast<uint32_t>(value);
        return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
    }
};

// Access returns a contiguous, readable window for exactly the requested bytes.
// No pointer is retained across calls: the document may remap its cache each time.
template<class Symbol, class Access, class Fold>
uint64_t Find(const Symbol* needle, size_t count, uint64_t start, uint64_t length,
              Access access, Fold fold) {
    static_assert(sizeof(Symbol) == 1 || sizeof(Symbol) == 2, "byte or UTF16 search only");
    if (!needle || count == 0 || count >= UINT32_MAX || count > SIZE_MAX / sizeof(Symbol) - 1)
        return NotFound;
    const size_t bytes = count * sizeof(Symbol);
    if (bytes > length || start > length - bytes) return NotFound;
    const uint64_t last = length - bytes;
    const size_t alphabet = size_t(1) << (8 * sizeof(Symbol));
    std::unique_ptr<uint32_t[]> skip(new(std::nothrow) uint32_t[alphabet]);
    if (!skip) return NotFound;
    for (size_t i = 0; i < alphabet; ++i) skip[i] = static_cast<uint32_t>(count + 1);
    for (size_t i = 0; i < count; ++i) skip[fold(needle[i])] = static_cast<uint32_t>(count - i);
    uint64_t position = start;
    for (;;) {
        const bool canAdvance = last - position >= sizeof(Symbol);
        const unsigned char* window = access(position, bytes + (canAdvance ? sizeof(Symbol) : 0));
        if (!window) return NotFound;
        size_t i = 0;
        for (; i < count; ++i) {
            Symbol candidate;
            memcpy(&candidate, window + i * sizeof(Symbol), sizeof(Symbol));
            if (fold(candidate) != fold(needle[i])) break;
        }
        if (i == count) return position;
        if (!canAdvance) return NotFound;
        Symbol following;
        memcpy(&following, window + bytes, sizeof(Symbol));
        const uint64_t distance = static_cast<uint64_t>(skip[fold(following)]) * sizeof(Symbol);
        if (distance > last - position) return NotFound;
        position += distance;
    }
}
}
