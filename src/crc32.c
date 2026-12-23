#include "crc32.h"

#include <assert.h>

#define POLYNOMIAL 0xedb88320

uint32_t crc32(uint32_t crc, const void *buf, size_t len)
{
    int k;
    const uint8_t *bytes = buf;

    assert(buf != NULL);

    crc = ~crc;

    while (len--) {
        crc ^= *bytes++;
        for (k = 0; k < 8; k++)
            crc = crc & 1 ? (crc >> 1) ^ POLYNOMIAL : crc >> 1;
    }

    return ~crc;
}
