#include "console.h"

#include <stdio.h>

#include "app.h"
#include "decode.h"
#include "pico/stdlib.h"
#include "storage.h"

static void print_help(void)
{
    printf("\nChirper console (read-only)\n"
           "  i  status\n"
           "  s  list slots\n"
           "  d  dump the capture in view, as recorded\n"
           "  c  dump it rebuilt with clean timing (what SEND plays in clean mode)\n"
           "  h  this help\n");
}

static void list_slots(void)
{
    /* `static`: a capture_t is 1 KB, too big for the stack. */
    static capture_t stored;
    decoded_t decoded;

    printf("\n");
    for (unsigned slot = 0; slot < STORAGE_SLOT_COUNT; slot++) {
        if (!storage_load(slot, &stored)) {
            printf("  slot %u: empty\n", slot + 1);
            continue;
        }
        printf("  slot %u: %u pulses, %u ms, %u Hz", slot + 1, (unsigned)stored.count,
               (unsigned)(capture_total_us(&stored) / 1000u), (unsigned)stored.freq_hz);
        if (decode_pwm(&stored, &decoded)) {
            printf(", %u-bit code 0x%0*llX", decoded.bits, (int)((decoded.bits + 3u) / 4u),
                   (unsigned long long)decoded.code);
        }
        printf("\n");
    }
}

/*
 * Print a capture in a plain-text format that is easy to read by eye and by
 * script: one pulse per line, "<level> <microseconds>".
 */
static void dump_capture(const capture_t *capture)
{
    if (capture->count == 0) {
        printf("\nnothing to dump: this slot is empty\n");
        return;
    }
    printf("\n# chirper capture v1\n");
    printf("freq_hz %u\n", (unsigned)capture->freq_hz);
    printf("count %u\n", (unsigned)capture->count);
    for (unsigned i = 0; i < capture->count; i++) {
        printf("%u %u\n", (i % 2u == 0u) ? 1u : 0u, (unsigned)capture->samples[i]);
    }
    printf("end\n");
}

void console_poll(void)
{
    /* Printing takes milliseconds; never do it while pulses are coming in. */
    if (app_is_busy()) {
        return;
    }

    /* A timeout of 0 means "return at once if no key is waiting". */
    int key = getchar_timeout_us(0);
    if (key < 0) {
        return;
    }

    switch (key) {
    case 'i':
        app_print_status();
        break;
    case 's':
        list_slots();
        break;
    case 'd':
        dump_capture(app_capture());
        break;
    case 'c': {
        const capture_t *clean = app_clean_capture();
        if (clean != NULL) {
            dump_capture(clean);
        } else {
            printf("\nnothing to dump: the capture in view could not be decoded\n");
        }
        break;
    }
    case '\r':
    case '\n':
        break;
    default:
        print_help();
        break;
    }
}
