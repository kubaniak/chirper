/*
 * cc1101_regs.h - the CC1101 register map (datasheet SWRS061, section 29).
 *
 * The chip has a 6-bit address space, used three ways:
 *   0x00..0x2E  configuration registers (read/write)
 *   0x30..0x3D  written without the burst bit: "command strobes" (one-byte commands)
 *               read WITH the burst bit:       read-only status registers
 *   0x3E, 0x3F  PATABLE (output power) and the packet FIFO
 */
#ifndef CC1101_REGS_H
#define CC1101_REGS_H

/* SPI header byte: bit 7 = read, bit 6 = burst, bits 5..0 = address */
#define CC1101_HEADER_READ  0x80
#define CC1101_HEADER_BURST 0x40

/* Configuration registers */
#define CC1101_IOCFG2   0x00 /* what GDO2 outputs */
#define CC1101_IOCFG1   0x01 /* what GDO1 outputs (shared with MISO) */
#define CC1101_IOCFG0   0x02 /* what GDO0 outputs */
#define CC1101_FIFOTHR  0x03
#define CC1101_SYNC1    0x04
#define CC1101_SYNC0    0x05
#define CC1101_PKTLEN   0x06
#define CC1101_PKTCTRL1 0x07
#define CC1101_PKTCTRL0 0x08 /* packet format: this is where "async serial" is chosen */
#define CC1101_ADDR     0x09
#define CC1101_CHANNR   0x0A
#define CC1101_FSCTRL1  0x0B /* intermediate frequency */
#define CC1101_FSCTRL0  0x0C
#define CC1101_FREQ2    0x0D /* carrier frequency, top byte */
#define CC1101_FREQ1    0x0E
#define CC1101_FREQ0    0x0F
#define CC1101_MDMCFG4  0x10 /* receive filter bandwidth + data rate exponent */
#define CC1101_MDMCFG3  0x11 /* data rate mantissa */
#define CC1101_MDMCFG2  0x12 /* modulation format (OOK lives here) */
#define CC1101_MDMCFG1  0x13
#define CC1101_MDMCFG0  0x14
#define CC1101_DEVIATN  0x15
#define CC1101_MCSM2    0x16
#define CC1101_MCSM1    0x17 /* state machine: what happens after RX/TX */
#define CC1101_MCSM0    0x18 /* state machine: when to calibrate */
#define CC1101_FOCCFG   0x19
#define CC1101_BSCFG    0x1A
#define CC1101_AGCCTRL2 0x1B /* automatic gain control */
#define CC1101_AGCCTRL1 0x1C
#define CC1101_AGCCTRL0 0x1D
#define CC1101_WOREVT1  0x1E
#define CC1101_WOREVT0  0x1F
#define CC1101_WORCTRL  0x20
#define CC1101_FREND1   0x21 /* RX front end */
#define CC1101_FREND0   0x22 /* TX front end: which PATABLE entries to use */
#define CC1101_FSCAL3   0x23 /* frequency synthesizer calibration */
#define CC1101_FSCAL2   0x24
#define CC1101_FSCAL1   0x25
#define CC1101_FSCAL0   0x26
#define CC1101_RCCTRL1  0x27
#define CC1101_RCCTRL0  0x28
#define CC1101_FSTEST   0x29
#define CC1101_PTEST    0x2A
#define CC1101_AGCTEST  0x2B
#define CC1101_TEST2    0x2C
#define CC1101_TEST1    0x2D
#define CC1101_TEST0    0x2E

/* Command strobes */
#define CC1101_SRES  0x30 /* reset the chip */
#define CC1101_SCAL  0x33 /* calibrate the frequency synthesizer */
#define CC1101_SRX   0x34 /* enter receive */
#define CC1101_STX   0x35 /* enter transmit */
#define CC1101_SIDLE 0x36 /* leave RX/TX, go idle */
#define CC1101_SNOP  0x3D /* do nothing; useful just to read the status byte */

/* Status registers (must be read with the burst bit set) */
#define CC1101_PARTNUM   0x30 /* always 0x00 on a CC1101 */
#define CC1101_VERSION   0x31 /* 0x14 on current chips; 0x04 on older ones */
#define CC1101_RSSI      0x34 /* received signal strength */
#define CC1101_MARCSTATE 0x35 /* the main radio state machine's current state */

/* Multi-byte registers */
#define CC1101_PATABLE 0x3E /* output power table */

/* MARCSTATE values we care about (datasheet table "MARCSTATE") */
#define CC1101_MARCSTATE_MASK 0x1F
#define CC1101_MARCSTATE_IDLE 0x01
#define CC1101_MARCSTATE_RX   0x0D
#define CC1101_MARCSTATE_TX   0x13

#endif /* CC1101_REGS_H */
