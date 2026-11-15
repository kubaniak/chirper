/*
 * ssd1306.h - SSD1306 128x64 OLED controller over I2C.
 *
 * This driver only moves bytes: it wakes the panel up and copies a
 * framebuffer to it. All drawing happens in framebuffer.c.
 */
#ifndef SSD1306_H
#define SSD1306_H

#include <stdbool.h>

#include "framebuffer.h"

/*
 * Set up the I2C pins and initialise the panel. Returns false if nothing
 * answers at the display's address; after that, ssd1306_flush() quietly does
 * nothing, so the rest of the firmware works without a display attached.
 */
bool ssd1306_init(void);

/* Copy the whole framebuffer to the panel. Takes about 25 ms at 400 kHz. */
void ssd1306_flush(const framebuffer_t *fb);

#endif /* SSD1306_H */
