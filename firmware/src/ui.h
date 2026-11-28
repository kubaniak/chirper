/*
 * ui.h - what goes on the 128x64 screen.
 *
 * The UI is a pure function of a small "view" struct: the app fills in what
 * is true right now, and ui_render() draws the matching screen from scratch.
 * The UI holds no state of its own and never decides anything, which keeps
 * it easy to change and lets `ui_preview` render every screen on a PC.
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

#include "framebuffer.h"
#include "spectrum.h"

typedef enum {
    UI_SCREEN_IDLE,   /* browsing slots */
    UI_SCREEN_LISTEN, /* receiver on, waiting for a signal */
    UI_SCREEN_RECORD, /* signal detected, recording it */
    UI_SCREEN_REVIEW, /* a fresh capture, not yet saved */
    UI_SCREEN_SEND,   /* transmitting */
    UI_SCREEN_LIST,   /* a menu: a list of choices, one highlighted */
    UI_SCREEN_SCAN,   /* the band scan */
} ui_screen_t;

#define UI_SCREEN_LAST UI_SCREEN_SCAN

/* A list screen shows this many lines at once, and scrolls for more. */
#define UI_LIST_ROWS 4

typedef struct {
    ui_screen_t screen;
    uint32_t freq_hz; /* the listening frequency, top right */

    unsigned slot; /* zero-based; shown to the user as slot + 1 */
    unsigned slot_count;

    /* The capture in view (IDLE, REVIEW, SEND) */
    uint16_t pulse_count; /* 0 = none */
    uint32_t duration_ms;
    uint32_t capture_freq_hz; /* what it was recorded on (IDLE mentions it if different) */
    uint16_t frames;          /* frames found in it; 0 = none */
    bool decoded;             /* the bits could be read out: */
    uint8_t code_bits;        /*   how many */
    uint64_t code;            /*   and what they are */
    bool clean;               /* SEND plays re-synthesized timings, not the recording */
    const uint16_t *wave;     /* one frame to draw, starting on an ON pulse; NULL = none */
    uint16_t wave_count;

    /* LISTEN */
    int rssi_dbm;
    int rssi_threshold_dbm;

    /* LIST */
    const char *list_title;
    const char *const *items;
    unsigned item_count;
    unsigned cursor; /* the highlighted item */

    /* SCAN */
    const spectrum_t *spectrum;
    bool zoomed; /* the close-up around one signal, rather than the whole band */

    const char *message; /* one-line status shown at the bottom, or NULL */
} ui_view_t;

/* Draw the screen described by *view into *fb. Does not touch hardware. */
void ui_draw(framebuffer_t *fb, const ui_view_t *view);

/* Draw into the UI's own framebuffer and send it to the display. */
void ui_render(const ui_view_t *view);

/* "433.92MHz" into buf (at least 12 bytes). Shared with the app's menus. */
void ui_format_mhz(char *buf, unsigned size, uint32_t freq_hz);

#endif /* UI_H */
