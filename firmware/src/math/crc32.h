#pragma once

/* CRC-32 (IEEE, reflected), bitwise: small, and nothing here is in a hurry.
 * Start from CRC32_INIT, feed the data in any number of pieces, then invert. */

#include <stdint.h>

#define CRC32_INIT 0xFFFFFFFFu

static inline uint32_t crc32_update(uint32_t crc, const void *data, uint32_t len) {
    const uint8_t *p = (const uint8_t *)data;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int b = 0; b < 8; b++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return crc;
}
