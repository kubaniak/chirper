/*
 * pulse_tx.h - drive a pin high and low for exact durations, using PIO.
 *
 * The "replay" half of Chirper. See pulse_tx.pio for how the timing is done.
 */
#ifndef PULSE_TX_H
#define PULSE_TX_H

#include <stddef.h>
#include <stdint.h>

/* Shortest pulse the PIO program can produce (its per-pulse overhead). */
#define PULSE_TX_MIN_US 3u

/* Take over the pin, drive it low, and start the PIO state machine. */
void pulse_tx_init(unsigned pin);

/*
 * Play a list of durations in microseconds. They alternate HIGH, LOW, HIGH,
 * LOW... starting with HIGH. Playback stops early rather than exceed
 * max_total_us, and the pin is always left LOW afterwards.
 *
 * Blocks until the last pulse has finished. Returns the microseconds played.
 */
uint32_t pulse_tx_play(const uint16_t *durations_us, size_t count, uint32_t max_total_us);

#endif /* PULSE_TX_H */
