/*
 * pulse_rx.h - measure how long a digital input stays high and low.
 *
 * This is the "capture" half of Chirper. The radio turns the on/off carrier
 * into a wire that goes high and low; this driver timestamps every change and
 * hands the main loop a stream of pulses: "high for 350 us", "low for
 * 1050 us", and so on.
 *
 * Concepts this file teaches: interrupts (ISRs), `volatile`, and a lock-free
 * ring buffer for passing data from an interrupt to the main loop.
 */
#ifndef PULSE_RX_H
#define PULSE_RX_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool level;           /* the level that just ENDED: true = high (carrier on) */
    uint32_t duration_us; /* how long the pin stayed at that level */
} pulse_t;

/* Claim the pin as an input. Does not start measuring. */
void pulse_rx_init(unsigned pin);

/* Start measuring: discards anything buffered and enables the edge interrupt. */
void pulse_rx_start(void);

/* Stop measuring: disables the edge interrupt. */
void pulse_rx_stop(void);

/*
 * Fetch the oldest finished pulse, if there is one. Call this often from the
 * main loop: the buffer holds about a thousand pulses and anything arriving
 * while it is full is dropped.
 */
bool pulse_rx_pop(pulse_t *out);

/* How many pulses have been dropped because the buffer was full. */
uint32_t pulse_rx_overruns(void);

#endif /* PULSE_RX_H */
