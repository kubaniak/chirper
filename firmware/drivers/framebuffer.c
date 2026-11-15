#include "framebuffer.h"

#include <string.h>

#include "font5x7.h"

void fb_clear(framebuffer_t *fb)
{
    memset(fb->data, 0, sizeof fb->data);
}

void fb_pixel(framebuffer_t *fb, int x, int y, bool on)
{
    if (x < 0 || x >= FB_WIDTH || y < 0 || y >= FB_HEIGHT) {
        return;
    }
    uint8_t *strip = &fb->data[x + (y / 8) * FB_WIDTH];
    uint8_t mask = (uint8_t)(1u << (y % 8));
    if (on) {
        *strip |= mask; /* OR sets the bit, leaving the other seven alone */
    } else {
        *strip &= (uint8_t)~mask; /* AND with the inverse clears it */
    }
}

bool fb_get_pixel(const framebuffer_t *fb, int x, int y)
{
    if (x < 0 || x >= FB_WIDTH || y < 0 || y >= FB_HEIGHT) {
        return false;
    }
    return (fb->data[x + (y / 8) * FB_WIDTH] >> (y % 8)) & 1u;
}

void fb_fill_rect(framebuffer_t *fb, int x, int y, int w, int h, bool on)
{
    for (int row = y; row < y + h; row++) {
        for (int col = x; col < x + w; col++) {
            fb_pixel(fb, col, row, on);
        }
    }
}

void fb_frame_rect(framebuffer_t *fb, int x, int y, int w, int h)
{
    fb_fill_rect(fb, x, y, w, 1, true);         /* top */
    fb_fill_rect(fb, x, y + h - 1, w, 1, true); /* bottom */
    fb_fill_rect(fb, x, y, 1, h, true);         /* left */
    fb_fill_rect(fb, x + w - 1, y, 1, h, true); /* right */
}

static void draw_glyph(framebuffer_t *fb, int x, int y, char c, bool on)
{
    if (c < FONT_FIRST_CHAR || c > FONT_LAST_CHAR) {
        c = '?';
    }
    const uint8_t *columns = font5x7[c - FONT_FIRST_CHAR];
    for (int col = 0; col < FONT_GLYPH_WIDTH; col++) {
        for (int row = 0; row < FONT_GLYPH_HEIGHT; row++) {
            if (columns[col] & (1u << row)) {
                fb_pixel(fb, x + col, y + row, on);
            }
        }
    }
}

void fb_text(framebuffer_t *fb, int x, int y, const char *text, bool on)
{
    for (; *text != '\0'; text++) {
        draw_glyph(fb, x, y, *text, on);
        x += FB_CHAR_WIDTH;
    }
}
