/*
 * flash_store.h - a handful of fixed-size storage slots at the end of flash.
 *
 * The Pico's 2 MB flash chip holds the firmware at the start. We reserve the
 * last few "sectors" (4 KB blocks) for saved captures, one slot per sector:
 *
 *     0 MB                                                    2 MB
 *     | firmware ........ | (unused) ............ | s0 | s1 | ... | s7 |
 *
 * Three facts about flash memory shape this interface:
 *   1. Erasing sets every bit to 1 and only works a whole 4 KB sector at a
 *      time. Writing ("programming") can only turn 1s into 0s. So changing
 *      even one byte means: erase the sector, write it all again.
 *   2. Each sector survives about 100,000 erases. Saving on a button press
 *      is fine; saving in a loop would wear it out in hours.
 *   3. Reading is free: flash is mapped into the address space, so stored
 *      data can be read through an ordinary pointer.
 *
 * This driver knows nothing about what is stored; see src/storage.c for the
 * record format.
 */
#ifndef FLASH_STORE_H
#define FLASH_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FLASH_STORE_SLOT_COUNT 8u
#define FLASH_STORE_SLOT_SIZE  4096u /* one flash sector */

/* False if the firmware image has grown into the storage area. */
bool flash_store_layout_ok(void);

/* Pointer to a slot's current contents (FLASH_STORE_SLOT_SIZE bytes). */
const uint8_t *flash_store_slot(unsigned slot);

/* Erase the slot and write `len` bytes to it. Verifies; false on failure. */
bool flash_store_write(unsigned slot, const uint8_t *data, size_t len);

/* Erase the slot (every byte reads back as 0xFF). */
bool flash_store_erase(unsigned slot);

#endif /* FLASH_STORE_H */
