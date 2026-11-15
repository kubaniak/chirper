/*
 * storage.h - save captures to numbered slots that survive power-off.
 *
 * This module decides *what* the bytes in a slot mean (the record format);
 * drivers/flash_store.c does the actual erasing and writing.
 */
#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "capture.h"
#include "flash_store.h"

#define STORAGE_SLOT_COUNT FLASH_STORE_SLOT_COUNT

/*
 * Read a slot into *out. Returns false - and leaves *out as an empty capture
 * - if the slot is empty or its contents fail validation.
 */
bool storage_load(unsigned slot, capture_t *out);

/* Write a capture to a slot, replacing what was there. */
bool storage_save(unsigned slot, const capture_t *capture);

/* Empty a slot. */
bool storage_erase(unsigned slot);

#endif /* STORAGE_H */
