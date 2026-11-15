#include "crc32.h"

uint32_t crc32_update(uint32_t crc, const void *data, size_t len)
{
    const uint8_t *bytes = data;

    /* The simple bit-at-a-time version: slow next to the table-driven one
     * found in libraries, but 15 lines, and we checksum 1 KB once per save. */
    crc = ~crc;
    for (size_t i = 0; i < len; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) {
            /* 0xEDB88320 is the CRC-32 polynomial, bit-reversed. */
            crc = (crc & 1u) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
        }
    }
    return ~crc;
}
