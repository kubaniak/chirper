#include "storage.h"

#include <stddef.h>
#include <string.h>

#include "crc32.h"

/*
 * The record format: a 16-byte header, then the samples.
 *
 *     offset  size  field
 *     0       4     magic    "CHRP": marks the slot as holding one of ours
 *     4       2     version  bump this if the layout ever changes
 *     6       2     count    number of samples that follow
 *     8       4     freq_hz
 *     12      4     crc32    over bytes 0..11 and all the samples
 *     16      2*N   samples
 *
 * Never trust what you read back from storage. An erased slot is all 0xFF, a
 * save interrupted by pulling the plug is half-written, and old firmware may
 * have used a different layout. The magic, version and CRC checks turn all
 * of those into a clean "this slot is empty".
 */
#define RECORD_MAGIC   0x50524843u /* the bytes 'C' 'H' 'R' 'P', little-endian */
#define RECORD_VERSION 1u

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t count;
    uint32_t freq_hz;
    uint32_t crc32;
} record_header_t;

/*
 * We copy this struct to flash byte for byte, so its layout IS the file
 * format. The compiler is allowed to insert padding between struct fields;
 * these fields are ordered so it has no reason to, and the assert turns any
 * surprise into a compile error instead of a corrupt record.
 */
_Static_assert(sizeof(record_header_t) == 16, "record header layout changed");

#define RECORD_MAX_SIZE (sizeof(record_header_t) + CAPTURE_MAX_SAMPLES * sizeof(uint16_t))
_Static_assert(RECORD_MAX_SIZE <= FLASH_STORE_SLOT_SIZE, "a record must fit in one slot");

static uint32_t record_crc(const record_header_t *header, const uint16_t *samples)
{
    /* offsetof(..., crc32) = "everything before the crc field". */
    uint32_t crc = crc32_update(0, header, offsetof(record_header_t, crc32));
    return crc32_update(crc, samples, header->count * sizeof(uint16_t));
}

bool storage_load(unsigned slot, capture_t *out)
{
    out->count = 0;
    out->freq_hz = 0;
    if (slot >= STORAGE_SLOT_COUNT) {
        return false;
    }

    const uint8_t *raw = flash_store_slot(slot);
    record_header_t header;
    memcpy(&header, raw, sizeof header);

    if (header.magic != RECORD_MAGIC || header.version != RECORD_VERSION) {
        return false;
    }
    /* Check the count BEFORE using it to read memory: a corrupt count must
     * not send us reading past the end of the slot. */
    if (header.count == 0 || header.count > CAPTURE_MAX_SAMPLES) {
        return false;
    }

    memcpy(out->samples, raw + sizeof header, header.count * sizeof(uint16_t));
    if (record_crc(&header, out->samples) != header.crc32) {
        return false;
    }

    out->count = header.count;
    out->freq_hz = header.freq_hz;
    return true;
}

bool storage_save(unsigned slot, const capture_t *capture)
{
    if (slot >= STORAGE_SLOT_COUNT || capture->count == 0 ||
        capture->count > CAPTURE_MAX_SAMPLES) {
        return false;
    }

    record_header_t header = {
        .magic = RECORD_MAGIC,
        .version = RECORD_VERSION,
        .count = capture->count,
        .freq_hz = capture->freq_hz,
    };
    header.crc32 = record_crc(&header, capture->samples);

    /* Assemble header + samples into one contiguous block. `static` because
     * 1 KB is too much to put on a microcontroller's small stack. */
    static uint8_t record[RECORD_MAX_SIZE];
    size_t samples_size = capture->count * sizeof(uint16_t);
    memcpy(record, &header, sizeof header);
    memcpy(record + sizeof header, capture->samples, samples_size);

    return flash_store_write(slot, record, sizeof header + samples_size);
}

bool storage_erase(unsigned slot)
{
    if (slot >= STORAGE_SLOT_COUNT) {
        return false;
    }
    return flash_store_erase(slot);
}
