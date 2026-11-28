/*
 * app.h - the application: a state machine that ties the drivers together.
 *
 *            CAP                 signal seen              signal gone
 *   IDLE ----------> LISTEN ------------------> RECORD ----------------> REVIEW
 *    ^  ^              |                           |                       |
 *    |  |    MENU      |           MENU            |   CAP (save) or       |
 *    |  +--------------+---------------------------+   MENU (discard)      |
 *    +---------------------------------------------------------------------+
 *    |
 *    | hold MENU                                        CAP in the zoom
 *    +-------> MENU --Scan--> SCAN <--> zoom -----------> LISTEN, tuned to
 *               |             (receive only)              the signal found
 *               +--Frequency--> FREQ: choose where LISTEN listens
 *               +--Replay clean/raw, Erase slot.   Hold MENU = back.
 *
 *   SEND in IDLE plays the current slot; SEND in REVIEW plays the unsaved
 *   capture. Those are the only two ways to transmit; in every other state
 *   SEND just moves a highlight or clears the scan. Transmitting blocks
 *   until done, then returns to the same state.
 *
 * A "state machine" just means: the device is always in exactly one named
 * state, and each state defines what the buttons do and what happens next.
 * Writing it down as a diagram first, then as a `switch`, is the standard way
 * to keep embedded UI logic from turning into a tangle of flags.
 */
#ifndef APP_H
#define APP_H

#include <stdbool.h>

#include "capture.h"

/* Bring up every driver and show the first screen. */
void app_init(void);

/* One turn of the main loop. Never blocks for long, except while sending. */
void app_step(void);

/* ---- For the serial console (console.c) ----------------------------------- */

/* True while listening or recording: the loop must not be held up. */
bool app_is_busy(void);

/* Print a status report to the serial port. */
void app_print_status(void);

/* The capture currently in view: the selected slot's, or an unsaved one. */
const capture_t *app_capture(void);

/* The capture in view rebuilt from its decoded bits with clean timing (what
 * SEND plays when clean replay is on), or NULL if it could not be decoded. */
const capture_t *app_clean_capture(void);

#endif /* APP_H */
