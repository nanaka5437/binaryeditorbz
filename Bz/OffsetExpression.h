#pragma once
#include <stdint.h>
#include <limits.h>

namespace BzOffset {
inline void SkipSpace(const char*& p) {
    while (*p && static_cast<unsigned char>(*p) <= ' ') ++p;
}

inline bool ReadNumber(const char*& p, int64_t& value) {
    SkipSpace(p);
    bool negative = false;
    int base = 16;
    if (*p == '%') { base = 10; ++p; }
    if (*p == '-' || *p == '+') { negative = *p == '-'; ++p; }
    if (*p == '%') { base = 10; ++p; }
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
    const char* begin = p;
    const uint64_t limit = static_cast<uint64_t>(INT64_MAX) + (negative ? 1u : 0u);
    uint64_t magnitude = 0;
    for (;;) {
        unsigned int digit;
        if (*p >= '0' && *p <= '9') digit = *p - '0';
        else if (*p >= 'a' && *p <= 'f') digit = *p - 'a' + 10;
        else if (*p >= 'A' && *p <= 'F') digit = *p - 'A' + 10;
        else break;
        if (digit >= static_cast<unsigned int>(base)) break;
        if (magnitude > (limit - digit) / base) return false;
        magnitude = magnitude * base + digit;
        ++p;
    }
    if (p == begin) return false;
    if (negative && magnitude == static_cast<uint64_t>(INT64_MAX) + 1u)
        value = INT64_MIN;
    else
        value = negative ? -static_cast<int64_t>(magnitude) : static_cast<int64_t>(magnitude);
    return true;
}

// The original search box evaluates operators from left to right, in hex by default.
inline bool Evaluate(const char* expression, int64_t& result) {
    if (!expression) return false;
    const char* p = expression;
    int64_t value;
    if (!ReadNumber(p, value)) return false;
    for (;;) {
        SkipSpace(p);
        if (!*p) { result = value; return true; }
        const char op = *p++;
        int64_t rhs;
        if (!ReadNumber(p, rhs)) return false;
        switch (op) {
        case '+':
            if ((rhs > 0 && value > INT64_MAX - rhs) || (rhs < 0 && value < INT64_MIN - rhs)) return false;
            value += rhs; break;
        case '-':
            if ((rhs > 0 && value < INT64_MIN + rhs) || (rhs < 0 && value > INT64_MAX + rhs)) return false;
            value -= rhs; break;
        case '*':
            if (value > 0) {
                if ((rhs > 0 && value > INT64_MAX / rhs) || (rhs < 0 && rhs < INT64_MIN / value)) return false;
            } else if (value < 0) {
                if ((rhs > 0 && value < INT64_MIN / rhs) || (rhs < 0 && value < INT64_MAX / rhs)) return false;
            }
            value *= rhs; break;
        case '/':
            if (rhs == 0 || (value == INT64_MIN && rhs == -1)) return false;
            value /= rhs; break;
        case '&': value &= rhs; break;
        case '|': value |= rhs; break;
        case '^': value ^= rhs; break;
        default: return false;
        }
    }
}

inline bool Resolve(uint64_t caret, uint64_t base, int64_t value, bool relative,
                    uint64_t length, uint64_t& destination) {
    uint64_t next;
    if (relative) {
        if (value < 0) {
            const uint64_t distance = static_cast<uint64_t>(-(value + 1)) + 1u;
            if (caret < distance) return false;
            next = caret - distance;
        } else {
            const uint64_t distance = static_cast<uint64_t>(value);
            if (distance > UINT64_MAX - caret) return false;
            next = caret + distance;
        }
    } else {
        if (value < 0 || static_cast<uint64_t>(value) < base) return false;
        next = static_cast<uint64_t>(value) - base;
    }
    if (next > length) return false;
    destination = next;
    return true;
}
}
