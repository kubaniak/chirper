#include <string.h>

#include "fake_flash_store.h"
#include "storage.h"
#include "test.h"

static capture_t original;
static capture_t loaded;

static void make_capture(capture_t *capture, uint16_t count)
{
    capture->freq_hz = 433920000u;
    capture->count = count;
    for (uint16_t i = 0; i < count; i++) {
        capture->samples[i] = (uint16_t)(300u + i * 7u);
    }
}

static void empty_slots_load_as_empty(void)
{
    fake_flash_reset();
    for (unsigned slot = 0; slot < STORAGE_SLOT_COUNT; slot++) {
        CHECK(!storage_load(slot, &loaded));
        CHECK_EQ(loaded.count, 0);
    }
}

static void save_then_load_round_trips(void)
{
    fake_flash_reset();
    make_capture(&original, 213);
    CHECK(storage_save(2, &original));
    CHECK(storage_load(2, &loaded));

    CHECK_EQ(loaded.count, 213);
    CHECK_EQ(loaded.freq_hz, 433920000u);
    CHECK(memcmp(loaded.samples, original.samples, 213 * sizeof(uint16_t)) == 0);

    /* The neighbours are untouched. */
    CHECK(!storage_load(1, &loaded));
    CHECK(!storage_load(3, &loaded));
}

static void a_full_size_capture_fits(void)
{
    fake_flash_reset();
    make_capture(&original, CAPTURE_MAX_SAMPLES);
    CHECK(storage_save(STORAGE_SLOT_COUNT - 1, &original));
    CHECK(storage_load(STORAGE_SLOT_COUNT - 1, &loaded));
    CHECK_EQ(loaded.count, CAPTURE_MAX_SAMPLES);
    CHECK_EQ(loaded.samples[CAPTURE_MAX_SAMPLES - 1], original.samples[CAPTURE_MAX_SAMPLES - 1]);
}

static void corruption_is_detected(void)
{
    /* Flip one bit in each part of the record in turn. Every one of them
     * must turn the slot into "empty" rather than into a wrong capture. */
    const size_t offsets[] = {
        0,   /* magic */
        4,   /* version */
        6,   /* count */
        8,   /* frequency */
        12,  /* the CRC itself */
        16,  /* first sample */
        115, /* a sample in the middle */
    };
    for (size_t i = 0; i < sizeof offsets / sizeof offsets[0]; i++) {
        fake_flash_reset();
        make_capture(&original, 100);
        CHECK(storage_save(0, &original));
        fake_flash_flip_bit(0, offsets[i]);

        CHECK(!storage_load(0, &loaded));
        CHECK_EQ(loaded.count, 0);
    }
}

static void erase_empties_a_slot(void)
{
    fake_flash_reset();
    make_capture(&original, 50);
    CHECK(storage_save(4, &original));
    CHECK(storage_load(4, &loaded));
    CHECK(storage_erase(4));
    CHECK(!storage_load(4, &loaded));
}

static void bad_arguments_are_refused(void)
{
    fake_flash_reset();
    make_capture(&original, 50);
    CHECK(!storage_save(STORAGE_SLOT_COUNT, &original)); /* no such slot */
    CHECK(!storage_load(STORAGE_SLOT_COUNT, &loaded));
    CHECK(!storage_erase(STORAGE_SLOT_COUNT));

    original.count = 0;
    CHECK(!storage_save(0, &original)); /* nothing to save */
    original.count = CAPTURE_MAX_SAMPLES + 1;
    CHECK(!storage_save(0, &original)); /* would read past the sample array */
}

void test_storage(void)
{
    empty_slots_load_as_empty();
    save_then_load_round_trips();
    a_full_size_capture_fits();
    corruption_is_detected();
    erase_empties_a_slot();
    bad_arguments_are_refused();
}
