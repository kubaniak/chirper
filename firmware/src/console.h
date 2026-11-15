/*
 * console.h - a tiny command line over USB serial, for looking inside.
 *
 * Open the Pico's serial port (docs/07 shows how) and press a key:
 *
 *     i   status: is the radio found, what is in the current slot
 *     s   list all slots
 *     d   dump the capture in view as text, for tools/analyze_capture.py
 *     h   help
 *
 * Deliberately read-only. Nothing typed here can make the device transmit;
 * that takes a finger on the SEND button (docs/03).
 */
#ifndef CONSOLE_H
#define CONSOLE_H

/* Handle at most one pending keystroke. Call from the main loop. */
void console_poll(void);

#endif /* CONSOLE_H */
