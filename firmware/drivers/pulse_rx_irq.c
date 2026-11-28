/*
 * pulse_rx_irq.c - pulse capture with a GPIO edge interrupt.
 *
 * One of the two implementations of pulse_rx.h; see that file. Build it with
 * cmake -DCHIRPER_PULSE_RX=IRQ. The PIO version (pulse_rx_pio.c) is the
 * default; this one is kept because it is simpler to read, it was the one
 * proven on the bench, and it makes a good fallback if the PIO version ever
 * misbehaves on your board.
 */
#include "pulse_rx.h"

#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/timer.h"
#include "pico/platform.h"

/*
 * The ring buffer
 * ---------------
 * The interrupt handler (ISR) can fire at any instant, even halfway through a
 * line of the main loop. The two must share data without corrupting it.
 *
 * A ring buffer with exactly one writer and one reader needs no locks:
 *   - only the ISR ever writes `head`  (where the next pulse goes in)
 *   - only the main loop writes `tail` (where the next pulse comes out)
 * Each side reads the other's index but never changes it, and a 16-bit index
 * is written in a single instruction on this CPU, so neither can ever see a
 * half-updated value.
 *
 * `volatile` tells the compiler "this can change behind your back, re-read it
 * from memory every time". Without it, the compiler may notice that the main
 * loop never changes `head`, keep an old copy in a register, and conclude the
 * buffer is empty forever.
 *
 * The size is a power of two so that wrapping an index around is a cheap AND
 * with RING_MASK instead of a division.
 */
#define RING_SIZE 1024u
#define RING_MASK (RING_SIZE - 1u)

/* One pulse packed into 32 bits: top bit = level, the rest = duration in us. */
#define PACK_LEVEL_BIT 0x80000000u

static volatile uint32_t ring[RING_SIZE];
static volatile uint32_t ring_end_us[RING_SIZE]; /* when each pulse ended */
static volatile uint16_t head;
static volatile uint16_t tail;
static volatile uint32_t overruns;

static unsigned rx_pin;
static bool last_level;       /* pin level as of the last edge we processed */
static uint32_t last_edge_us; /* timestamp of that edge */

/*
 * The interrupt handler. Runs on every rising and falling edge of the pin.
 *
 * ISR rules: do the minimum, never block, never printf. Here: read a
 * timestamp, do one subtraction, store one word.
 *
 * __not_in_flash_func puts this function in RAM. Code normally runs straight
 * from the flash chip through a small cache, and a cache miss would add tens
 * of microseconds of unpredictable delay before we read the clock. From RAM
 * the delay is short and, more importantly, the same every time.
 */
static void __not_in_flash_func(edge_isr)(uint gpio, uint32_t events)
{
    (void)events;
    if (gpio != rx_pin) {
        return;
    }
    uint32_t now = time_us_32();

    /* Trust the pin, not the event flags. If a pulse was so short that the
     * pin is already back where it was, we see no change and ignore it, which
     * is exactly what we want to do with a glitch that narrow. */
    bool level = gpio_get(rx_pin);
    if (level == last_level) {
        return;
    }

    /* Unsigned subtraction gives the right answer even when the 32-bit
     * microsecond counter wraps around (every 71 minutes). */
    uint32_t duration = now - last_edge_us;
    if (duration >= PACK_LEVEL_BIT) {
        duration = PACK_LEVEL_BIT - 1u;
    }
    uint32_t packed = duration | (last_level ? PACK_LEVEL_BIT : 0u);

    last_level = level;
    last_edge_us = now;

    uint16_t next = (uint16_t)((head + 1u) & RING_MASK);
    if (next == tail) {
        overruns++; /* full: the main loop is not keeping up, drop this pulse */
        return;
    }
    ring[head] = packed;
    ring_end_us[head] = now;
    head = next; /* publish only after the data is in place */
}

void pulse_rx_init(unsigned pin)
{
    rx_pin = pin;
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_down(pin); /* a defined level even if the radio is unplugged */

    /* The SDK has one callback for all GPIO interrupts; we are its only user
     * (the buttons are polled, see buttons.c). */
    gpio_set_irq_callback(&edge_isr);
    irq_set_enabled(IO_IRQ_BANK0, true);
}

void pulse_rx_start(void)
{
    pulse_rx_stop();

    /* The ISR is off, so it is safe to reset its state from here. */
    head = 0;
    tail = 0;
    overruns = 0;
    last_level = gpio_get(rx_pin);
    last_edge_us = time_us_32();

    gpio_set_irq_enabled(rx_pin, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, true);
}

void pulse_rx_stop(void)
{
    gpio_set_irq_enabled(rx_pin, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL, false);
}

bool pulse_rx_pop(pulse_t *out)
{
    if (tail == head) {
        return false; /* empty */
    }
    uint32_t packed = ring[tail];
    out->end_us = ring_end_us[tail];
    tail = (uint16_t)((tail + 1u) & RING_MASK);

    out->level = (packed & PACK_LEVEL_BIT) != 0;
    out->duration_us = packed & ~PACK_LEVEL_BIT;
    return true;
}

uint32_t pulse_rx_overruns(void)
{
    return overruns;
}

const char *pulse_rx_method(void)
{
    return "GPIO edge interrupt";
}
