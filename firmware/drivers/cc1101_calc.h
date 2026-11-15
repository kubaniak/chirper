/*
 * cc1101_calc.h - the arithmetic behind a few CC1101 register values.
 *
 * These are pure functions (no hardware access) kept apart from cc1101.c so
 * that the host unit tests can check them on your PC. Getting a frequency
 * word wrong does not crash anything; it silently transmits on the wrong
 * frequency, so it is worth testing.
 */
#ifndef CC1101_CALC_H
#define CC1101_CALC_H

#include <stdbool.h>
#include <stdint.h>

/* Every common CC1101 module carries a 26 MHz crystal. (A few use 27 MHz. If
 * yours does, every frequency comes out about 4 % high: change this.) */
#define CC1101_XTAL_HZ 26000000u

/*
 * Carrier frequency -> the 24-bit value for the FREQ2/FREQ1/FREQ0 registers.
 *
 * Datasheet:  f_carrier = f_xtal / 2^16 * FREQ
 * so          FREQ      = f_carrier * 2^16 / f_xtal
 *
 * f_carrier * 65536 overflows 32 bits, hence the 64-bit intermediate. Adding
 * half the divisor before dividing rounds to nearest instead of truncating.
 */
static inline uint32_t cc1101_freq_to_word(uint32_t freq_hz)
{
    uint64_t scaled = ((uint64_t)freq_hz << 16) + CC1101_XTAL_HZ / 2;
    return (uint32_t)(scaled / CC1101_XTAL_HZ);
}

/* The chip's synthesizer only covers three bands (datasheet section 4.2). */
static inline bool cc1101_freq_supported(uint32_t freq_hz)
{
    return (freq_hz >= 300000000u && freq_hz <= 348000000u) ||
           (freq_hz >= 387000000u && freq_hz <= 464000000u) ||
           (freq_hz >= 779000000u && freq_hz <= 928000000u);
}

/*
 * The RSSI register holds a signed (two's complement) number in units of
 * 0.5 dB, with a fixed 74 dB offset (datasheet section 17.3):
 *
 *   dBm = (int8_t)raw / 2 - 74
 */
static inline int cc1101_rssi_to_dbm(uint8_t raw)
{
    int half_db = (raw >= 128) ? (int)raw - 256 : (int)raw;
    return half_db / 2 - 74;
}

/*
 * PATABLE code for about 0 dBm (1 mW) of output power. The code is not a
 * linear scale and differs per band; these come from the datasheet's
 * "Optimum PATABLE settings" table. 1 mW is plenty across a room and is
 * within the license-free limit everywhere we care about, so Chirper offers
 * no higher setting.
 */
static inline uint8_t cc1101_pa_code_0dbm(uint32_t freq_hz)
{
    if (freq_hz < 360000000u) {
        return 0x51; /* 315 MHz band */
    }
    if (freq_hz < 600000000u) {
        return 0x60; /* 433 MHz band */
    }
    if (freq_hz < 900000000u) {
        return 0x50; /* 868 MHz band */
    }
    return 0x8E; /* 915 MHz band */
}

#endif /* CC1101_CALC_H */
