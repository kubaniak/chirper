/*
 * pulse_rx.h - measure how long a digital input stays high and low.
 *
 * This is the "capture" half of Chirper. The radio turns the on/off carrier
 * into a wire that goes high and low; this driver measures every level and
 * hands the main loop a stream of pulses: "high for 350 us", "low for
 * 1050 us", and so on.
 *
 * There are two implementations of this one interface, chosen at build time
 * (cmake -DCHIRPER_PULSE_RX=PIO or IRQ):
 *
 *   pulse_rx_pio.c  (default) a PIO state machine times each level to half a
 *                   microsecond and DMA copies the results into RAM. The CPU
 *                   is not involved at all until it reads them.
 *   pulse_rx_irq.c  an interrupt on every edge reads the microsecond clock.
 *                   Simpler, and good to a few microseconds; it is the
 *                   version that was proven on the bench in Phase 2.
 *
 * Nothing outside this driver can tell which one is in use. That is the
 * point of a driver interface: the app asks for pulses, not for interrupts
 * or state machines.
 */
#ifndef PULSE_RX_H
#define PULSE_RX_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool level;           /* the level that just ENDED: true = high (carrier on) */
    uint32_t duration_us; /* how long the pin stayed at that level */
    uint32_t end_us;      /* when it ended, on the time_us_32() clock */
} pulse_t;

/* Claim the pin as an input. Does not start measuring. */
void pulse_rx_init(unsigned pin);

/* Start measuring: discards anything buffered and starts from scratch. */
void pulse_rx_start(void);

/* Stop measuring. */
void pulse_rx_stop(void);

/*
 * Fetch the oldest finished pulse, if there is one. Call this often while
 * measuring: the buffer holds about a thousand pulses and anything arriving
 * while it is full is lost.
 */
bool pulse_rx_pop(pulse_t *out);

/* How many pulses have been lost because the buffer was full. If this is
 * not 0, the end_us timestamps of later pulses can no longer be trusted. */
uint32_t pulse_rx_overruns(void);

/* Which implementation this build uses, for the status report. */
const char *pulse_rx_method(void);

#endif /* PULSE_RX_H */
