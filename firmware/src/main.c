/*
 * Chirper - capture a 433 MHz OOK remote and replay it on a button press.
 *
 * Start reading here, then follow the calls:
 *
 *   main.c      this file: the "super-loop"
 *   app.c       the state machine - what the device does and when
 *   capture.c   how a recorded signal is represented and cleaned up
 *   ui.c        what is drawn on the screen
 *   storage.c   how captures are saved to flash
 *   ../drivers  one file per piece of hardware
 *
 * docs/06-how-it-works.md explains the whole signal path end to end.
 */
#include "app.h"
#include "console.h"
#include "pico/stdlib.h"

int main(void)
{
    /* Bring up printf over the USB cable (it appears as a serial port on
     * your PC). Does not wait for anyone to connect. */
    stdio_init_all();

    app_init();

    /*
     * The super-loop: there is no operating system, so main() never returns.
     * It goes round forever, and each pass gives every part of the firmware
     * a brief turn. The one rule that keeps this working: nothing called
     * from here may block for long.
     */
    while (true) {
        app_step();
        console_poll();
    }
}
