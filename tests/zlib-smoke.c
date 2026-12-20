#include <stdio.h>
#include <string.h>
#include "zlib.h"

int main(void)
{
    unsigned char input[4096];
    unsigned char compressed[8192];
    unsigned char output[4096];
    uLongf compressedSize = sizeof(compressed);
    uLongf outputSize = sizeof(output);
    unsigned int i;

    if (strcmp(zlibVersion(), ZLIB_VERSION) != 0) {
        fprintf(stderr, "zlib source/header version mismatch\n");
        return 1;
    }
    for (i = 0; i < sizeof(input); ++i)
        input[i] = (unsigned char)((i * 31u) ^ (i >> 4));
    if (compress2(compressed, &compressedSize, input, sizeof(input), Z_BEST_COMPRESSION) != Z_OK) {
        fprintf(stderr, "compression failed\n");
        return 2;
    }
    if (uncompress(output, &outputSize, compressed, compressedSize) != Z_OK ||
        outputSize != sizeof(input) || memcmp(input, output, sizeof(input)) != 0) {
        fprintf(stderr, "decompression round trip failed\n");
        return 3;
    }
    printf("PASS: zlib %s, 4096-byte round trip\n", zlibVersion());
    return 0;
}
