#include "ssd1306.h"

#include <string.h>

#include "board.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

/*
 * I2C in one paragraph
 * --------------------
 * Two wires shared by every device on the bus: SCL (clock) and SDA (data).
 * Each transfer starts with a 7-bit address, and only the device with that
 * address responds, by pulling SDA low for one clock: an "ACK". No ACK means
 * nobody is home, which is how ssd1306_init() detects a missing display.
 * Devices only ever pull the wires LOW; resistors pull them back up. Display
 * modules have those resistors on board.
 *
 * Talking to the SSD1306
 * ----------------------
 * After the address, the first byte says what the rest of the transfer is:
 *   0x00 -> the following bytes are commands
 *   0x40 -> the following bytes are pixel data
 */
#define CONTROL_COMMAND 0x00
#define CONTROL_DATA    0x40

/* Long enough for a full frame, short enough not to hang on a stuck bus. */
#define I2C_TIMEOUT_US 100000

static bool present;

static bool write_bytes(const uint8_t *bytes, size_t len)
{
    int written = i2c_write_timeout_us(OLED_I2C, OLED_I2C_ADDR, bytes, len, false, I2C_TIMEOUT_US);
    return written == (int)len;
}

/* The power-up sequence from the SSD1306 datasheet's application note, for a
 * 128x64 panel that generates its own drive voltage (all the common modules). */
static const uint8_t init_sequence[] = {
    CONTROL_COMMAND,
    0xAE,       /* display off while we configure it */
    0xD5, 0x80, /* clock divider: default */
    0xA8, 0x3F, /* multiplex ratio: 64 rows */
    0xD3, 0x00, /* no vertical offset */
    0x40,       /* start at row 0 */
    0x8D, 0x14, /* enable the charge pump (the on-board voltage booster) */
    0x20, 0x00, /* horizontal addressing: after each byte, move one column
                   right, wrapping to the next page - so a full frame is one
                   continuous stream */
    0xA1,       /* mirror columns... */
    0xC8,       /* ...and rows: together, rotate 180 degrees. This puts pixel
                   (0,0) top-left with the header pins along the top edge.
                   Use 0xA0 and 0xC0 if your picture is upside down. */
    0xDA, 0x12, /* panel wiring layout for 128x64 */
    0x81, 0x7F, /* contrast: medium */
    0xD9, 0xF1, /* pre-charge period */
    0xDB, 0x40, /* VCOMH deselect level */
    0xA4,       /* show RAM contents (0xA5 = force all pixels on, a handy test) */
    0xA6,       /* normal, not inverted */
    0x2E,       /* scrolling off */
    0xAF,       /* display on */
};

bool ssd1306_init(void)
{
    i2c_init(OLED_I2C, OLED_I2C_HZ);
    gpio_set_function(PIN_OLED_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_OLED_SCL, GPIO_FUNC_I2C);
    /* Weak internal pull-ups, in case the module has none of its own. */
    gpio_pull_up(PIN_OLED_SDA);
    gpio_pull_up(PIN_OLED_SCL);

    present = write_bytes(init_sequence, sizeof init_sequence);
    return present;
}

void ssd1306_flush(const framebuffer_t *fb)
{
    if (!present) {
        return;
    }

    /* Tell the panel the next data covers the whole screen. */
    static const uint8_t set_window[] = {
        CONTROL_COMMAND,
        0x21, 0, FB_WIDTH - 1,      /* columns 0..127 */
        0x22, 0, FB_HEIGHT / 8 - 1, /* pages 0..7 */
    };
    if (!write_bytes(set_window, sizeof set_window)) {
        return;
    }

    /* The control byte and the pixels must go out as one transfer, so they
     * need to sit next to each other in memory. `static` keeps this 1 KB
     * buffer off the stack. */
    static uint8_t frame[1 + FB_BYTES];
    frame[0] = CONTROL_DATA;
    memcpy(&frame[1], fb->data, FB_BYTES);
    write_bytes(frame, sizeof frame);
}
