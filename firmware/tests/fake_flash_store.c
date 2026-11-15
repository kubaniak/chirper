/*
 * A stand-in for drivers/flash_store.c that keeps the "flash" in ordinary
 * memory. It implements the same header, so storage.c cannot tell the
 * difference - which is the payoff of keeping storage.c free of hardware
 * calls: its logic can be tested without a Pico.
 */
#include "fake_flash_store.h"

#include <string.h>

#include "flash_store.h"

static uint8_t slots[FLASH_STORE_SLOT_COUNT][FLASH_STORE_SLOT_SIZE];

void fake_flash_reset(void)
{
    memset(slots, 0xFF, sizeof slots);
}

void fake_flash_flip_bit(unsigned slot, size_t byte_offset)
{
    slots[slot][byte_offset] ^= 0x01;
}

bool flash_store_layout_ok(void)
{
    return true;
}

const uint8_t *flash_store_slot(unsigned slot)
{
    return slots[slot];
}

bool flash_store_write(unsigned slot, const uint8_t *data, size_t len)
{
    if (slot >= FLASH_STORE_SLOT_COUNT || len > FLASH_STORE_SLOT_SIZE) {
        return false;
    }
    memset(slots[slot], 0xFF, FLASH_STORE_SLOT_SIZE);
    memcpy(slots[slot], data, len);
    return true;
}

bool flash_store_erase(unsigned slot)
{
    if (slot >= FLASH_STORE_SLOT_COUNT) {
        return false;
    }
    memset(slots[slot], 0xFF, FLASH_STORE_SLOT_SIZE);
    return true;
}
