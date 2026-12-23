#pragma once

#include <stdint.h>

/// Start of every encoded amoeba, in host byte order. The items follow it.
struct amoeba_header
{
    union {
        uint16_t u16;
        uint8_t bytes[2];
    } signature;
    struct {
        uint8_t minor;
        uint8_t patch;
    } version;
    uint32_t crc;   ///< CRC-32 of the whole encoding, with this field as zero
    uint32_t size;  ///< Size, in bytes, of the items
};
