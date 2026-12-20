#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <memory>
#include <new>
#include <type_traits>

namespace BzSearch {
static const uint64_t NotFound = UINT64_MAX;
struct Exact {
    template<class Symbol> uint32_t operator()(Symbol value) const {
        typedef typename std::make_unsigned<Symbol>::type USymbol;
        return static_cast<uint32_t>(static_cast<USymbol>(value));
    }
};
struct AsciiIgnoreCase {
    template<class Symbol> uint32_t operator()(Symbol value) const {
        typedef typename std::make_unsigned<Symbol>::type USymbol;
        uint32_t c = static_cast<uint32_t>(static_cast<USymbol>(value));
        return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
    }
};

template<class Symbol, class Access, class Fold>
uint64_t FindAligned(const Symbol* needle, size_t count, size_t bytes, uint64_t start, uint64_t last,
                     const uint32_t* skip, Access& access, Fold& fold) {
    if (start > last) return NotFound;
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
    uint64_t best = FindAligned(needle, count, bytes, start, last, skip.get(), access, fold);
    if (sizeof(Symbol) == 2 && start < last) {
        const uint64_t oddLimit = (best != NotFound && best > 0) ? (best - 1) : last;
        const uint64_t odd = FindAligned(needle, count, bytes, start + 1, oddLimit, skip.get(), access, fold);
        if (odd != NotFound && (best == NotFound || odd < best)) {
            best = odd;
        }
    }
    return best;
}
}
