#pragma once

#include <stdint.h>

/*
 * The header's flags say which byte order the encoding's multi-byte fields are
 * in: the header's CRC and size, each item's tag, its 2 and 4 byte length, and
 * the value of an item of the 2, 4 or 8 byte type (an integer or a float).
 * Other values are arbitrary bytes and are never converted.
 *
 * The library writes the host's byte order and reads either, converting
 * foreign data to host order while it validates it, so in memory the items are
 * always in host order.
 */
#define HEADER_FLAG_BIG_ENDIAN  0x01
/// Every flag this version understands; a decoder rejects any other bit
#define HEADER_FLAGS_KNOWN      (HEADER_FLAG_BIG_ENDIAN)

/// Size, in bytes, of the encoded header, and the offsets of its fields
#define HEADER_SIZE             12
#define HEADER_SIGNATURE_OFFSET 0
#define HEADER_MINOR_OFFSET     2
#define HEADER_FLAGS_OFFSET     3
#define HEADER_CRC_OFFSET       4
#define HEADER_SIZE_OFFSET      8

static inline int host_is_big_endian(void)
{
    const uint16_t one = 1;
    return *(const uint8_t *)&one == 0;
}

// Read and write fields of the encoding in a given byte order, at any alignment
static inline uint16_t load16(const void *src, int big)
{
    const uint8_t *b = src;
    return big ? (uint16_t)((b[0] << 8) | b[1]) : (uint16_t)(b[0] | (b[1] << 8));
}

static inline uint32_t load32(const void *src, int big)
{
    const uint8_t *b = src;
    if (big)
        return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | (uint32_t)b[3];
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static inline void store16(void *dst, uint16_t v, int big)
{
    uint8_t *b = dst;
    b[big ? 0 : 1] = (uint8_t)(v >> 8);
    b[big ? 1 : 0] = (uint8_t)v;
}

static inline void store32(void *dst, uint32_t v, int big)
{
    uint8_t *b = dst;
    for (int i = 0; i < 4; i++)
        b[big ? 3 - i : i] = (uint8_t)(v >> (8 * i));
}

/// The header's fields, as host values. The items follow it.
struct amoeba_header
{
    uint8_t signature[2];
    uint8_t minor;      ///< Format version
    uint8_t flags;      ///< HEADER_FLAG_*
    uint32_t crc;       ///< CRC-32 of the whole encoding, with this field as zero
    uint32_t size;      ///< Size, in bytes, of the items
};

/// Write @p hdr, with its CRC and size in the byte order its flags give
static inline void header_pack(uint8_t out[HEADER_SIZE], const struct amoeba_header *hdr)
{
    int big = (hdr->flags & HEADER_FLAG_BIG_ENDIAN) != 0;
    out[HEADER_SIGNATURE_OFFSET] = hdr->signature[0];
    out[HEADER_SIGNATURE_OFFSET + 1] = hdr->signature[1];
    out[HEADER_MINOR_OFFSET] = hdr->minor;
    out[HEADER_FLAGS_OFFSET] = hdr->flags;
    store32(out + HEADER_CRC_OFFSET, hdr->crc, big);
    store32(out + HEADER_SIZE_OFFSET, hdr->size, big);
}

/// Read a header, taking the byte order of its CRC and size from its flags
static inline void header_unpack(struct amoeba_header *hdr, const uint8_t in[HEADER_SIZE])
{
    hdr->signature[0] = in[HEADER_SIGNATURE_OFFSET];
    hdr->signature[1] = in[HEADER_SIGNATURE_OFFSET + 1];
    hdr->minor = in[HEADER_MINOR_OFFSET];
    hdr->flags = in[HEADER_FLAGS_OFFSET];
    int big = (hdr->flags & HEADER_FLAG_BIG_ENDIAN) != 0;
    hdr->crc = load32(in + HEADER_CRC_OFFSET, big);
    hdr->size = load32(in + HEADER_SIZE_OFFSET, big);
}
