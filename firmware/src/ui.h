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

typedef enum {
    UI_SCREEN_IDLE,      /* browsing slots */
    UI_SCREEN_LISTEN,    /* receiver on, waiting for a signal */
    UI_SCREEN_RECORD,    /* signal detected, recording it */
    UI_SCREEN_REVIEW,    /* a fresh capture, not yet saved */
    UI_SCREEN_SEND,      /* transmitting */
} ui_screen_t;

typedef struct {
    ui_screen_t screen;
    uint32_t freq_hz;

    unsigned slot;       /* zero-based; shown to the user as slot + 1 */
    unsigned slot_count;

    uint16_t pulse_count; /* size of the capture in view; 0 = none */
    uint32_t duration_ms;

    int rssi_dbm; /* only used by the LISTEN screen */
    int rssi_threshold_dbm;

    const char *message; /* one-line status shown at the bottom, or NULL */
} ui_view_t;

/* Draw the screen described by *view into *fb. Does not touch hardware. */
void ui_draw(framebuffer_t *fb, const ui_view_t *view);

/* Draw into the UI's own framebuffer and send it to the display. */
void ui_render(const ui_view_t *view);

#endif /* UI_H */
