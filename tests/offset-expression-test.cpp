#include "../Bz/OffsetExpression.h"
#include <stdio.h>
#include <stdlib.h>

static void Check(bool condition, const char* label) {
    if (!condition) { fprintf(stderr, "FAIL: %s\n", label); exit(1); }
}
static void Value(const char* expression, int64_t expected) {
    int64_t value = 123;
    Check(BzOffset::Evaluate(expression, value) && value == expected, expression);
}
static void Invalid(const char* expression) {
    int64_t value = 123;
    Check(!BzOffset::Evaluate(expression, value) && value == 123, expression);
}
int main() {
    Value("100000020", INT64_C(4294967328));
    Value("%4294967328", INT64_C(4294967328));
    Value("0x100000020", INT64_C(4294967328));
    Value("FFFFFFFF+21", INT64_C(4294967328));
    Value("10+2*3", 0x36); // Deliberately left to right.
    Value("%10+2*3", 36);
    Value(" -20 ", -32);
    Value("-%32", -32);
    Value("%-32", -32);
    Value("FF & F0 | 3 ^ 1", 0xF2);
    Value("-1 & FF", 255);
    Value("FFFFFFFF", INT64_C(4294967295));
    Value("7FFFFFFFFFFFFFFF", INT64_MAX);
    Value("-8000000000000000", INT64_MIN);
    Value("-2*-3", 6);
    Value("-8000000000000000/2", INT64_MIN / 2);
    Invalid(""); Invalid(" "); Invalid("0x"); Invalid("%A");
    Invalid("10 20"); Invalid("1+"); Invalid("1/0"); Invalid("1?2");
    Invalid("8000000000000000"); Invalid("10000000000000000");
    Invalid("-8000000000000001"); Invalid("7FFFFFFFFFFFFFFF+1");
    Invalid("-8000000000000000-1"); Invalid("7FFFFFFFFFFFFFFF*2");
    Invalid("-8000000000000000*-1"); Invalid("-8000000000000000/-1");
    uint64_t destination = 9;
    const uint64_t length = UINT64_C(4295032832);
    Check(BzOffset::Resolve(0, 0, INT64_C(4294967328), false, length, destination) && destination == UINT64_C(4294967328), "absolute >4GiB");
    Check(BzOffset::Resolve(UINT64_C(4294967328), 123, -32, true, length, destination) && destination == UINT64_C(4294967296), "relative negative >4GiB");
    Check(BzOffset::Resolve(0, 16, 32, false, length, destination) && destination == 16, "display base");
    Check(BzOffset::Resolve(0, 0, static_cast<int64_t>(length), false, length, destination) && destination == length, "EOF allowed");
    destination = 9;
    Check(!BzOffset::Resolve(0, 0, static_cast<int64_t>(length + 1), false, length, destination) && destination == 9, "EOF+1 rejected without moving");
    Check(!BzOffset::Resolve(0, 0, -1, true, length, destination), "relative underflow");
    Check(!BzOffset::Resolve(0, 32, 16, false, length, destination), "base underflow");
    Check(!BzOffset::Resolve(UINT64_MAX, 0, 1, true, UINT64_MAX, destination), "relative overflow");
    Check(!BzOffset::Resolve(0, 0, INT64_MIN, true, length, destination), "minimum negative displacement");
    printf("PASS: 64-bit offset expressions, checked arithmetic, bounds, and legacy syntax\n");
    return 0;
}
