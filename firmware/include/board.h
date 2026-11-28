/*
 * board.h - every pin number and board-level (wiring) constant lives here.
 *
 * Keep in sync with hardware/pinout.md. If you move a wire, this is the only
 * file in the firmware that should need to change.
 *
 * Behaviour tunables (thresholds, limits, frequency) are NOT here; they live
 * in config.h. Rule of thumb: board.h describes the *wiring*, config.h
 * describes the *behaviour*.
 */
#ifndef BOARD_H
#define BOARD_H

/* ---- Buttons ------------------------------------------------------------
 * Each button connects its GPIO to GND. We enable the RP2040's internal
 * pull-up, so the pin reads 1 when released and 0 when pressed ("active low").
 */
#define PIN_BUTTON_MENU    13
#define PIN_BUTTON_CAPTURE 14
#define PIN_BUTTON_SEND    15

/* ---- CC1101 radio on SPI0 -----------------------------------------------
 * 1 MHz is far below the chip's 6.5 MHz limit. Slow edges survive long
 * breadboard jumper wires, and nothing here needs the speed.
 */
#define RADIO_SPI      spi0
#define RADIO_SPI_HZ   (1000 * 1000)
#define PIN_RADIO_MISO 16
#define PIN_RADIO_CSN  17
#define PIN_RADIO_SCK  18
#define PIN_RADIO_MOSI 19

/*
 * The two general-purpose "GDO" pins carry the raw on/off data, one pin per
 * direction, so neither end ever has to change who is driving the wire:
 *
 *   GDO0: Pico -> radio. In transmit, the radio switches its carrier on while
 *         this pin is high. The CC1101 hard-wires this role to GDO0.
 *   GDO2: radio -> Pico. In receive, the radio drives this pin high while it
 *         hears a carrier.
 */
#define PIN_RADIO_GDO0_TX_DATA 20
#define PIN_RADIO_GDO2_RX_DATA 21

/* ---- SSD1306 OLED on I2C0 ------------------------------------------------ */
#define OLED_I2C      i2c0
#define OLED_I2C_HZ   (400 * 1000)
#define OLED_I2C_ADDR 0x3C /* some modules are 0x3D: check the solder jumper */
#define PIN_OLED_SDA  4
#define PIN_OLED_SCL  5

/* ---- PIO blocks ------------------------------------------------------------
 * The RP2040 has two PIO blocks, each with four state machines sharing 32
 * instructions of program memory. Playback (3 instructions) and capture
 * (13) would fit in one, but a block each keeps them from ever competing.
 */
#define PULSE_TX_PIO pio0 /* plays pulses out on GDO0 */
#define PULSE_RX_PIO pio1 /* times pulses coming in on GDO2 (PIO capture build) */

/*
 * The status LED is not defined here: the SDK already knows where each
 * board's LED is (PICO_DEFAULT_LED_PIN, GPIO25 on a plain Pico). See
 * drivers/led.c.
 */

#endif /* BOARD_H */
