/*
 * cc1101.h - driver for the TI CC1101 sub-GHz transceiver.
 *
 * How Chirper uses this chip
 * --------------------------
 * The CC1101 is normally a *packet* radio: you hand it bytes, it adds a
 * preamble and sync word and sends them. Cheap remotes do not speak in
 * packets it understands, so we use its "asynchronous serial" mode instead,
 * where the chip is reduced to two very simple jobs:
 *
 *   receive:  GDO2 pin is high whenever a carrier is being heard
 *   transmit: the carrier is on whenever the GDO0 pin is driven high
 *
 * That is OOK (on-off keying): the data is nothing but *when* the carrier is
 * on and for how long. This driver sets the chip up for that and switches it
 * between idle, receive and transmit. Measuring and generating the pulse
 * timings is the job of pulse_rx (_pio.c or _irq.c) and pulse_tx.c.
 *
 * SPI protocol in one paragraph (datasheet section 10)
 * ----------------------------------------------------
 * Pull CSn low, wait for MISO to go low (the chip saying "my crystal is
 * running"), then send a header byte: bit 7 = read, bit 6 = burst,
 * bits 5..0 = address. While you send the header, the chip sends back a
 * status byte. A second byte carries the register value in either direction.
 */
#ifndef CC1101_H
#define CC1101_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cc1101_regs.h"

/*
 * Set up the SPI pins, reset the chip, check it answers, and load the OOK
 * configuration. Returns false if no chip responds or if the registers do not
 * read back as written (usually a wiring problem).
 */
bool cc1101_init(void);

/* VERSION register as read during init: 0x14 on a current, genuine chip. */
uint8_t cc1101_version(void);

/* ---- Radio control -------------------------------------------------------- */

/*
 * Tune to a carrier frequency in Hz and select about 0 dBm of transmit power
 * for that band. Leaves the chip idle. Returns false if the chip cannot
 * synthesize that frequency.
 */
bool cc1101_set_frequency(uint32_t freq_hz);

/* Enter receive. Demodulated on/off data appears on GDO2. False on timeout. */
bool cc1101_start_rx(void);

/*
 * Enter transmit. From this moment the carrier follows GDO0, so make sure
 * that pin is being driven low first. False on timeout.
 */
bool cc1101_start_tx(void);

/* Leave RX or TX. The carrier is guaranteed off once this returns true. */
bool cc1101_idle(void);

/* Signal strength at the antenna right now, in dBm. Only meaningful in RX. */
int cc1101_read_rssi_dbm(void);

/*
 * Choose the receive filter: the narrowest of the chip's 16 settings that is
 * at least `hz` wide. Takes effect the next time RX starts.
 */
void cc1101_set_rx_bandwidth(uint32_t hz);

/*
 * For a spectrum scan: tune to freq_hz, enter RX, wait settle_us for the gain
 * control to settle, then take `reads` signal-strength readings and return the
 * strongest, in dBm. Leaves the radio in RX. Receive only: never transmits.
 * Returns CC1101_RSSI_INVALID if the chip cannot tune there or will not enter RX.
 *
 * Blocks for about a millisecond, most of it the synthesizer calibrating.
 */
#define CC1101_RSSI_INVALID (-999) /* far below anything the chip can report (-138) */
int cc1101_measure_rssi_dbm(uint32_t freq_hz, uint32_t settle_us, unsigned reads);

/* ---- Raw register access (for experiments and for the driver itself) ------ */

uint8_t cc1101_strobe(uint8_t strobe);       /* send a command, returns status byte */
uint8_t cc1101_read_reg(uint8_t addr);       /* read a configuration register */
void cc1101_write_reg(uint8_t addr, uint8_t value);
uint8_t cc1101_read_status(uint8_t addr);    /* read a status register (0x30..0x3D) */
void cc1101_write_burst(uint8_t addr, const uint8_t *data, size_t len);

#endif /* CC1101_H */
