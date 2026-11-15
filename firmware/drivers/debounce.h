/*
 * debounce.h - turn a noisy button signal into clean press events.
 *
 * Why this exists: a push button is two bits of metal slapping together.
 * For a few milliseconds after you press or release it, the contact bounces,
 * and the pin reads 1,0,1,1,0,1... A CPU is fast enough to see every bounce
 * as a separate press. "Debouncing" means refusing to believe a new level
 * until it has held steady for a while (20 ms here).
 *
 * This file is pure logic, with no GPIO: you tell it the raw reading and the
 * time, it tells you if something happened. That makes it testable on a PC
 * (tests/test_debounce.c feeds it a recorded bounce). buttons.c connects it
 * to real pins.
 */
#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    PRESS_NONE,
    PRESS_SHORT, /* pressed and released; reported on release */
    PRESS_LONG,  /* held past the long-press time; reported while still held */
} press_t;

typedef struct {
    uint32_t debounce_ms;
    uint32_t long_press_ms;

    bool stable;            /* the debounced state: true = pressed */
    bool last_raw;          /* the previous raw reading */
    uint32_t changed_at_ms; /* when the raw reading last changed */
    uint32_t pressed_at_ms; /* when the debounced press began */
    bool long_reported;     /* this press already produced PRESS_LONG */
} debounce_t;

void debounce_init(debounce_t *d, uint32_t debounce_ms, uint32_t long_press_ms);

/* Feed in the current raw reading. Call every few milliseconds or faster. */
press_t debounce_update(debounce_t *d, bool raw_pressed, uint32_t now_ms);

#endif /* DEBOUNCE_H */
