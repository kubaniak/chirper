#include "pulse_tx.h"

#include "board.h"
#include "hardware/clocks.h"
#include "hardware/pio.h"
#include "pico/stdlib.h"
#include "pulse_tx.pio.h" /* generated from pulse_tx.pio at build time */

static PIO pio;
static uint sm;     /* which of the PIO block's four state machines we own */
static uint offset; /* where our program was loaded in PIO instruction memory */
static uint tx_pin;

/* Pack one pulse the way pulse_tx.pio expects it. */
static uint32_t encode(bool level, uint32_t duration_us)
{
    if (duration_us < PULSE_TX_MIN_US) {
        duration_us = PULSE_TX_MIN_US;
    }
    return ((duration_us - PULSE_TX_MIN_US) << 1) | (level ? 1u : 0u);
}

/* Put the state machine at the top of its program with the pin low. */
static void start_state_machine(void)
{
    pio_sm_config config = pulse_tx_program_get_default_config(offset);

    /* The `out pins` instruction drives exactly one pin: ours. */
    sm_config_set_out_pins(&config, tx_pin, 1);
    /* Shift right (bit 0 comes out first), autopull after all 32 bits. */
    sm_config_set_out_shift(&config, true, true, 32);
    /* We only ever send to the state machine, so give the receive FIFO's four
     * slots to the transmit side: eight pulses of slack instead of four. */
    sm_config_set_fifo_join(&config, PIO_FIFO_JOIN_TX);
    /* Divide the system clock (125 MHz) down to 1 MHz: one tick = 1 us. */
    sm_config_set_clkdiv(&config, (float)clock_get_hz(clk_sys) / 1000000.0f);

    pio_sm_init(pio, sm, offset, &config);
    pio_sm_set_pins_with_mask(pio, sm, 0u, 1u << tx_pin);
    pio_sm_set_enabled(pio, sm, true);
}

void pulse_tx_init(unsigned pin)
{
    pio = PULSE_TX_PIO;
    tx_pin = pin;
    offset = pio_add_program(pio, &pulse_tx_program);
    sm = pio_claim_unused_sm(pio, true);

    /* Order matters: make the pin a low output inside PIO first, and only
     * then hand the physical pin over to PIO. That way it never glitches high. */
    pio_sm_set_pins_with_mask(pio, sm, 0u, 1u << tx_pin);
    pio_sm_set_consecutive_pindirs(pio, sm, tx_pin, 1, true);
    pio_gpio_init(pio, tx_pin);

    start_state_machine();
}

uint32_t pulse_tx_play(const uint16_t *durations_us, size_t count, uint32_t max_total_us)
{
    uint32_t total_us = 0;

    for (size_t i = 0; i < count; i++) {
        uint32_t duration = durations_us[i];
        if (duration < PULSE_TX_MIN_US) {
            duration = PULSE_TX_MIN_US;
        }
        if (total_us + duration > max_total_us) {
            break;
        }
        bool level = (i % 2u) == 0; /* even entries are HIGH, odd are LOW */
        /* Blocks while the FIFO is full, so this loop naturally runs at the
         * speed the state machine consumes pulses. */
        pio_sm_put_blocking(pio, sm, encode(level, duration));
        total_us += duration;
    }

    /* Whatever the last pulse was, finish LOW so the carrier is off. */
    pio_sm_put_blocking(pio, sm, encode(false, PULSE_TX_MIN_US));

    /* Wait until the state machine has played everything. It raises its
     * "stalled" flag when it wants another word and the FIFO is empty. The
     * flag is sticky, so clear it first and then wait for it to come back.
     * The queue holds at most 8 pulses of at most 65.5 ms each, so a full
     * second means something is wrong. */
    uint32_t stalled = 1u << (PIO_FDEBUG_TXSTALL_LSB + sm);
    absolute_time_t deadline = make_timeout_time_ms(1000);
    pio->fdebug = stalled;
    while (!(pio->fdebug & stalled)) {
        if (time_reached(deadline)) {
            /* Should be impossible. Stop, empty the queue, start clean. */
            pio_sm_set_enabled(pio, sm, false);
            pio_sm_clear_fifos(pio, sm);
            start_state_machine();
            break;
        }
    }
    return total_us;
}
