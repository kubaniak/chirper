/* Extra controls for the RAM-backed stand-in for drivers/flash_store.c. */
#ifndef FAKE_FLASH_STORE_H
#define FAKE_FLASH_STORE_H

#include <stddef.h>

/* Return every slot to the erased state (all 0xFF). */
void fake_flash_reset(void);

/* Flip one bit, as a worn-out or half-written flash cell would. */
void fake_flash_flip_bit(unsigned slot, size_t byte_offset);

#endif /* FAKE_FLASH_STORE_H */
