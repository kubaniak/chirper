/*
 * framebuffer.h - a 128x64 one-bit-per-pixel image held in RAM.
 *
 * Drawing never touches the display. It only flips bits in this buffer; the
 * whole buffer is then sent to the OLED in one go (ssd1306_flush). Keeping
 * the two apart means drawing is fast, there is no flicker from half-drawn
 * screens, and - because nothing in here is hardware - the same code runs on
 * your PC, which is how `ui_preview` shows you the screens without a device.
 *
 * Memory layout (chosen to match what the SSD1306 expects, so flushing is a
 * plain copy): the screen is 8 "pages", each 8 pixels tall. Each byte is a
 * vertical strip of 8 pixels, bit 0 at the top.
 *
 *     byte index = x + (y / 8) * 128        bit = y % 8
 */
#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdbool.h>
#include <stdint.h>

#define FB_WIDTH  128
#define FB_HEIGHT 64
#define FB_BYTES  (FB_WIDTH * FB_HEIGHT / 8)

/* One text cell: a 5x7 glyph plus one pixel of spacing right and below. */
#define FB_CHAR_WIDTH  6
#define FB_CHAR_HEIGHT 8
#define FB_TEXT_COLUMNS (FB_WIDTH / FB_CHAR_WIDTH) /* 21 */

typedef struct {
    uint8_t data[FB_BYTES];
} framebuffer_t;

void fb_clear(framebuffer_t *fb);

/* Set (on = true) or clear one pixel. Off-screen coordinates are ignored. */
void fb_pixel(framebuffer_t *fb, int x, int y, bool on);
bool fb_get_pixel(const framebuffer_t *fb, int x, int y);

/* Filled rectangle, and a one-pixel outline. */
void fb_fill_rect(framebuffer_t *fb, int x, int y, int w, int h, bool on);
void fb_frame_rect(framebuffer_t *fb, int x, int y, int w, int h);

/* Draw text with its top-left corner at (x, y). Lit pixels if on = true;
 * pass false to draw dark text over a filled rectangle (inverse video). */
void fb_text(framebuffer_t *fb, int x, int y, const char *text, bool on);

#endif /* FRAMEBUFFER_H */
