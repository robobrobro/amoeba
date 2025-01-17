#pragma once

#include <stddef.h>
#include <stdint.h>

uint32_t crc32(uint32_t crc, void *buf, size_t len);
