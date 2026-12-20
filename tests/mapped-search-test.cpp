#include "../Bz/MappedSearch.h"
#include <vector>
#include <stdio.h>
#include <stdlib.h>

static void Check(bool value, const char* label) {
    if (!value) { fprintf(stderr, "FAIL: %s\n", label); exit(1); }
}
template<class Symbol, class Fold>
static uint64_t Naive(const std::vector<Symbol>& data, const std::vector<Symbol>& needle, size_t start, Fold fold) {
    if (needle.empty() || needle.size() > data.size() || start > data.size() - needle.size()) return BzSearch::NotFound;
    for (size_t p = start; p <= data.size() - needle.size(); ++p) {
        size_t i = 0;
        for (; i < needle.size() && fold(data[p+i]) == fold(needle[i]); ++i) {}
        if (i == needle.size()) return p * sizeof(Symbol);
    }
    return BzSearch::NotFound;
}
template<class Symbol, class Fold>
static void Compare(const std::vector<Symbol>& data, const std::vector<Symbol>& needle, Fold fold) {
    const unsigned char* raw = reinterpret_cast<const unsigned char*>(data.data());
    const size_t length = data.size() * sizeof(Symbol);
    for (size_t start = 0; start <= data.size() + 1; ++start) {
        auto access = [raw, length](uint64_t offset, size_t bytes) -> const unsigned char* {
            Check(offset <= length && bytes <= length - offset, "cache request beyond EOF");
            return raw + static_cast<size_t>(offset);
        };
        const uint64_t actual = BzSearch::Find(needle.data(), needle.size(), start * sizeof(Symbol), length, access, fold);
        Check(actual == Naive(data, needle, start, fold), "search disagrees with independent naive reference");
    }
}
int main() {
    Compare<unsigned char>({0, 1, 0xFE, 0xFF}, {0xFE, 0xFF}, BzSearch::Exact());
    Compare<unsigned char>({0, 1, 0xFF}, {0xFF}, BzSearch::Exact());
    Compare<unsigned char>({}, {1}, BzSearch::Exact());
    Compare<unsigned char>({1}, {1, 2}, BzSearch::Exact());
    Compare<unsigned char>({1}, {}, BzSearch::Exact());
    Compare<unsigned char>({1,0,2,1,0,2}, {1,0,2}, BzSearch::Exact());
    Compare<unsigned char>({'a','B','c','A','b','C'}, {'A','B','C'}, BzSearch::AsciiIgnoreCase());
    Compare<uint16_t>({0x100,0x101,0x100,0x102,0x103}, {0x100,0x102}, BzSearch::AsciiIgnoreCase());
    Compare<uint16_t>({'a',0x1234,'A',0x1234}, {'A',0x1234}, BzSearch::AsciiIgnoreCase());
    Compare<uint16_t>({1,2,3}, {3}, BzSearch::AsciiIgnoreCase());
    uint32_t seed = 1;
    for (int round = 0; round < 500; ++round) {
        std::vector<unsigned char> data(32), needle(1 + static_cast<size_t>(round % 8));
        for (size_t i = 0; i < data.size(); ++i) { seed = seed * 1664525u + 1013904223u; data[i] = static_cast<unsigned char>((seed >> 24) % 7); }
        for (size_t i = 0; i < needle.size(); ++i) needle[i] = data[data.size() - needle.size() + i];
        Compare(data, needle, BzSearch::Exact());
        std::vector<uint16_t> wide(data.begin(), data.end()), wideNeedle(needle.begin(), needle.end());
        for (size_t i = 0; i < wide.size(); ++i) wide[i] = static_cast<uint16_t>(wide[i] * 257 + 'A');
        for (size_t i = 0; i < wideNeedle.size(); ++i) wideNeedle[i] = static_cast<uint16_t>(wideNeedle[i] * 257 + 'A');
        Compare(wide, wideNeedle, BzSearch::AsciiIgnoreCase());
    }
    const uint64_t base = UINT64_C(4294967280);
    std::vector<unsigned char> region(64, 0);
    region[30] = 0xFE; region[31] = 0xFF;
    const unsigned char needle[] = {0xFE,0xFF};
    auto largeAccess = [&region,base](uint64_t offset, size_t bytes) -> const unsigned char* {
        Check(offset >= base && offset - base <= region.size() && bytes <= region.size() - (offset-base), "large offset cache bounds");
        return region.data() + static_cast<size_t>(offset-base);
    };
    Check(BzSearch::Find(needle, 2, base, base+region.size(), largeAccess, BzSearch::Exact()) == base+30, "match above 4GiB");
    std::vector<unsigned char> boundary(130,0);
    boundary[63]=0xFE;boundary[64]=0xFF;
    Compare(boundary,std::vector<unsigned char>{0xFE,0xFF},BzSearch::Exact());
    std::vector<unsigned char> remapped(3);
    auto remappingAccess = [&boundary,&remapped](uint64_t offset, size_t bytes) -> const unsigned char* {
        Check(offset <= boundary.size() && bytes <= boundary.size()-offset, "remapped window bounds");
        memcpy(remapped.data(), boundary.data()+static_cast<size_t>(offset), bytes);
        return remapped.data();
    };
    Check(BzSearch::Find(needle,2,0,boundary.size(),remappingAccess,BzSearch::Exact()) == 63, "reused mapping buffer at boundary");
    puts("PASS: EOF, short/empty files, NULs, cache boundaries, UTF16, >4GiB and reference comparisons");
    return 0;
}
