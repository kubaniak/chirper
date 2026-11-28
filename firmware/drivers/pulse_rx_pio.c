/*
 * pulse_rx_pio.c - pulse capture with a PIO state machine and DMA.
 *
 * One of the two implementations of pulse_rx.h (the default; see that file).
 *
 *     GDO2 pin --> PIO state machine --> RX FIFO --> DMA --> ring[] in RAM
 *                  (times each level)    (4 words)   (copies   (1024 words)
 *                                                    each word)
 *                                                                 |
 *                                        main loop: pulse_rx_pop()
 *
 * Compare pulse_rx_irq.c, where the CPU itself is interrupted on every edge.
 * Here the CPU is not involved at all while a signal arrives: PIO measures,
 * DMA moves, and the CPU reads the results whenever it gets round to it.
 * That is the usual RP2040 pattern for anything fast and regular, and it
 * means a slow moment in the main loop can no longer disturb the timing.
 *
 * Concepts this file teaches: PIO input, DMA, and a ring buffer whose
 * "head" is maintained by hardware.
 */
#include "pulse_rx.h"

#include "board.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/sync.h"
#include "hardware/timer.h"
#include "pulse_rx.pio.h" /* generated from pulse_rx.pio at build time */

/* The state machine runs at 2 MHz: 2 ticks per microsecond. */
#define TICKS_PER_US 2u

/*
 * The ring buffer. DMA's "ring" mode wraps the write address every 2^n
 * bytes, so the buffer must be exactly that size and aligned to it: then
 * wrapping is just the hardware ignoring the top address bits.
 */
#define RING_BITS  12u                                    /* 2^12 bytes = 4 KB */
#define RING_WORDS ((1u << RING_BITS) / sizeof(uint32_t)) /* 1024 */
#define RING_MASK  (RING_WORDS - 1u)

/* Treat the ring as full a few words early: while we read one slot, DMA may
 * already be writing the next few, and they must never be the same slot. */
#define RING_SAFETY_WORDS 8u

static volatile uint32_t ring[RING_WORDS] __attribute__((aligned(1u << RING_BITS)));

/*
 * DMA counts down how many words it still has to move. We give it far more
 * than a recording could ever need (2^28, the most the RP2350 can count;
 * the RP2040 could do 2^32), so "words written so far" is simply the
 * starting count minus what is left. The CPU keeps its own count of words
 * read. Write count minus read count = words waiting.
 */
#define DMA_TRANSFERS 0x0FFFFFFFu

static PIO pio;
static uint sm;
static uint offset;
static int dma_channel;
static pio_sm_config sm_config;

static uint32_t words_read;
static uint32_t overruns;
static uint32_t start_us; /* time_us_32() when the state machine started */
/* Sum of every decoded level so far: the time since start_us, in ticks. Wraps
 * after 35 minutes; a recording lasts seconds and restarts it from zero. */
static uint32_t elapsed_ticks;

void pulse_rx_init(unsigned pin)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_down(pin); /* a defined level even if the radio is unplugged */

    pio = PULSE_RX_PIO;
    offset = (uint)pio_add_program(pio, &pulse_rx_program);
    sm = pio_claim_unused_sm(pio, true);
    dma_channel = dma_claim_unused_channel(true);

    sm_config = pulse_rx_program_get_default_config(offset);
    /* `jmp pin` tests this pin. PIO can read any GPIO, so the pin does not
     * need to be handed over to PIO the way an output does: it stays an
     * ordinary input, and the state machine just watches it. */
    sm_config_set_jmp_pin(&sm_config, pin);
    /* Shift right, so `in null, 1` pushes a 0 in at the top (see the .pio);
     * no autopush, the program pushes when it chooses to. */
    sm_config_set_in_shift(&sm_config, true, false, 32);
    /* 125 MHz / 62.5 = 2 MHz. The divider has 8 fractional bits, so 62.5 is
     * exact; at other system clocks it is close enough to average out. */
    sm_config_set_clkdiv(&sm_config, (float)clock_get_hz(clk_sys) / (TICKS_PER_US * 1000000.0f));
}

void pulse_rx_stop(void)
{
    pio_sm_set_enabled(pio, sm, false);
    dma_channel_abort((uint)dma_channel);
}

void pulse_rx_start(void)
{
    pulse_rx_stop();

    /* Reset the state machine: empty FIFOs, program counter at the top. */
    pio_sm_init(pio, sm, offset, &sm_config);

    /* DMA: from the state machine's RX FIFO (always the same address) into
     * the ring (moving forward one word at a time, wrapping every 4 KB),
     * paced by the FIFO's "data available" signal (DREQ). */
    dma_channel_config dma = dma_channel_get_default_config((uint)dma_channel);
    channel_config_set_transfer_data_size(&dma, DMA_SIZE_32);
    channel_config_set_read_increment(&dma, false);
    channel_config_set_write_increment(&dma, true);
    channel_config_set_ring(&dma, true, RING_BITS);
    channel_config_set_dreq(&dma, pio_get_dreq(pio, sm, false));
    dma_channel_configure((uint)dma_channel, &dma, ring, &pio->rxf[sm], DMA_TRANSFERS, true);

    words_read = 0;
    overruns = 0;
    elapsed_ticks = 0;
    start_us = time_us_32();
    pio_sm_set_enabled(pio, sm, true);
}

/* Words DMA has written so far. The hardware updates the count after each
 * write has completed, so a word counted here is safely in RAM. */
static uint32_t words_written(void)
{
    uint32_t remaining = dma_hw->ch[dma_channel].transfer_count & DMA_TRANSFERS;
    return DMA_TRANSFERS - remaining;
}

/* Undo the PIO program's encoding: see "Exact tick counts" in pulse_rx.pio. */
static void decode_word(uint32_t word, bool *level, uint32_t *ticks)
{
    *level = (word >> 31) != 0;
    if (*level) {
        *ticks = 3u + 2u * (0xFFFFFFFFu - word);
    } else {
        *ticks = 4u + 2u * (0x7FFFFFFFu - word);
    }
}

bool pulse_rx_pop(pulse_t *out)
{
    uint32_t written = words_written();
    if (written == words_read) {
        return false; /* nothing new */
    }
    if (written - words_read >= RING_WORDS - RING_SAFETY_WORDS) {
        /* The DMA has lapped us (or is about to) and overwritten words we
         * never read. They are gone, and with them the running time total,
         * so start reading afresh from the newest word and report the loss. */
        overruns += written - words_read;
        words_read = written;
        return false;
    }

    /* Make sure the read of `ring` below cannot be done before the read of
     * the DMA count above, by the compiler or the CPU. */
    __dmb();
    uint32_t word = ring[words_read & RING_MASK];
    words_read++;

    uint32_t ticks;
    decode_word(word, &out->level, &ticks);
    elapsed_ticks += ticks;

    /* Round to the nearest microsecond. */
    out->duration_us = (ticks + TICKS_PER_US / 2u) / TICKS_PER_US;
    out->end_us = start_us + elapsed_ticks / TICKS_PER_US;
    return true;
}

uint32_t pulse_rx_overruns(void)
{
    return overruns;
}

const char *pulse_rx_method(void)
{
    return "PIO state machine + DMA";
}
