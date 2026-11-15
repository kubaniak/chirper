/*
 * crc32.h - a checksum for detecting corrupted data.
 *
 * A CRC condenses any amount of data into 32 bits such that almost any
 * accidental change to the data changes the result. We store one next to
 * each saved capture; when loading, we recompute it and compare. A mismatch
 * means the slot is empty, half-written (power lost mid-save) or corrupt.
 *
 * This is the standard CRC-32 used by zip, PNG and Ethernet, so you can check
 * it against any online calculator: the CRC of the text "123456789" is
 * 0xCBF43926.
 */
#ifndef CRC32_H
#define CRC32_H

#include <stddef.h>
#include <stdint.h>

/*
 * Checksum `len` bytes. To checksum data that is in several pieces, pass the
 * previous result back in as `crc`; start with 0.
 */
uint32_t crc32_update(uint32_t crc, const void *data, size_t len);

#endif /* CRC32_H */
