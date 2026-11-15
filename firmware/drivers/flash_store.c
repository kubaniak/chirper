#include "flash_store.h"

#include <string.h>

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

_Static_assert(FLASH_STORE_SLOT_SIZE == FLASH_SECTOR_SIZE, "a slot must be exactly one sector");

/* Offset of slot 0 from the start of the flash chip. */
#define STORE_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_STORE_SLOT_COUNT * FLASH_STORE_SLOT_SIZE)

/* The linker script defines this symbol at the end of the firmware image. Only
 * its *address* means anything. */
extern char __flash_binary_end;

/* Programming works in whole 256-byte pages, so data is staged here first,
 * padded out with 0xFF (the erased value). */
static uint8_t staging[FLASH_STORE_SLOT_SIZE];

static uint32_t slot_offset(unsigned slot)
{
    return STORE_OFFSET + slot * FLASH_STORE_SLOT_SIZE;
}

bool flash_store_layout_ok(void)
{
    /* XIP_BASE is the address at which the flash chip appears in memory. */
    return (uintptr_t)&__flash_binary_end <= XIP_BASE + STORE_OFFSET;
}

const uint8_t *flash_store_slot(unsigned slot)
{
    return (const uint8_t *)(XIP_BASE + slot_offset(slot));
}

/*
 * The dangerous part. Our own code normally *runs from* the flash chip. While
 * the chip is busy erasing or programming it cannot be read, so for those few
 * milliseconds no code in flash may run - and that includes every interrupt
 * handler. Hence: interrupts off, do the work (the SDK's flash functions live
 * in RAM for exactly this reason), interrupts back on.
 *
 * The cost: with interrupts off for the ~50 ms an erase takes, USB serial
 * may hiccup. Acceptable for a save button.
 */
static void erase_and_program(uint32_t offset, const uint8_t *data, size_t len)
{
    uint32_t saved = save_and_disable_interrupts();
    flash_range_erase(offset, FLASH_SECTOR_SIZE);
    if (len > 0) {
        flash_range_program(offset, data, len);
    }
    restore_interrupts(saved);
}

bool flash_store_write(unsigned slot, const uint8_t *data, size_t len)
{
    if (slot >= FLASH_STORE_SLOT_COUNT || len > FLASH_STORE_SLOT_SIZE || !flash_store_layout_ok()) {
        return false;
    }

    /* Round the length up to a whole number of pages. */
    size_t padded_len = (len + FLASH_PAGE_SIZE - 1) & ~(size_t)(FLASH_PAGE_SIZE - 1);
    memset(staging, 0xFF, padded_len);
    memcpy(staging, data, len);

    erase_and_program(slot_offset(slot), staging, padded_len);

    /* Read it back through the memory map and compare. */
    return memcmp(flash_store_slot(slot), data, len) == 0;
}

bool flash_store_erase(unsigned slot)
{
    if (slot >= FLASH_STORE_SLOT_COUNT || !flash_store_layout_ok()) {
        return false;
    }
    erase_and_program(slot_offset(slot), NULL, 0);
    return flash_store_slot(slot)[0] == 0xFF;
}
