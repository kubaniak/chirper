/*
 * buttons.h - the three push buttons.
 *
 * Polling vs. interrupts: the buttons are *polled* - the main loop simply
 * looks at them every time round, thousands of times a second. A human press
 * lasts at least 50 ms, so there is nothing to miss, and polling makes
 * debouncing trivial. Compare pulse_rx_irq.c, which must use an interrupt because
 * its events are a thousand times shorter.
 */
#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdbool.h>

#include "debounce.h"

typedef enum {
    BUTTON_CAPTURE,
    BUTTON_SEND,
    BUTTON_MENU,
    BUTTON_COUNT,
} button_id_t;

typedef struct {
    button_id_t button;
    press_t press; /* PRESS_SHORT or PRESS_LONG */
} button_event_t;

void buttons_init(void);

/* Check the buttons. Returns true and fills *event if one was pressed. */
bool buttons_poll(button_event_t *event);

#endif /* BUTTONS_H */
