#include "font5x7.h"
#include "framebuffer.h"
#include "test.h"

static framebuffer_t fb;

static int count_lit(void)
{
    int lit = 0;
    for (int y = 0; y < FB_HEIGHT; y++) {
        for (int x = 0; x < FB_WIDTH; x++) {
            lit += fb_get_pixel(&fb, x, y);
        }
    }
    return lit;
}

static void pixels_land_in_the_right_bit(void)
{
    fb_clear(&fb);
    CHECK_EQ(count_lit(), 0);

    fb_pixel(&fb, 0, 0, true);
    CHECK_EQ(fb.data[0], 0x01); /* top-left: byte 0, bit 0 */

    fb_pixel(&fb, 3, 10, true);
    CHECK_EQ(fb.data[3 + 1 * FB_WIDTH], 0x04); /* page 1, bit 10 % 8 = 2 */

    fb_pixel(&fb, 127, 63, true);
    CHECK_EQ(fb.data[FB_BYTES - 1], 0x80); /* bottom-right: last byte, top bit */

    fb_pixel(&fb, 0, 0, false);
    CHECK_EQ(fb.data[0], 0x00);
    CHECK_EQ(count_lit(), 2);
}

static void drawing_off_screen_is_harmless(void)
{
    fb_clear(&fb);
    fb_pixel(&fb, -1, 0, true);
    fb_pixel(&fb, 0, -1, true);
    fb_pixel(&fb, FB_WIDTH, 0, true);
    fb_pixel(&fb, 0, FB_HEIGHT, true);
    fb_fill_rect(&fb, 120, 60, 50, 50, true); /* hangs off the corner */
    fb_text(&fb, 100, 60, "clipped text", true);

    /* Only the on-screen part of the rectangle is drawn: 8 x 4 pixels. The
     * real test is that AddressSanitizer saw no out-of-bounds write. */
    CHECK(count_lit() >= 8 * 4);
    CHECK(!fb_get_pixel(&fb, -1, 0));
    CHECK(!fb_get_pixel(&fb, FB_WIDTH, FB_HEIGHT));
}

static void rectangles(void)
{
    fb_clear(&fb);
    fb_fill_rect(&fb, 10, 10, 5, 4, true);
    CHECK_EQ(count_lit(), 20);

    fb_clear(&fb);
    fb_frame_rect(&fb, 0, 0, 10, 6);
    CHECK_EQ(count_lit(), 2 * 10 + 2 * 4); /* the perimeter */
    CHECK(!fb_get_pixel(&fb, 5, 3));       /* hollow inside */
}

static void text_renders_glyphs(void)
{
    fb_clear(&fb);
    fb_text(&fb, 0, 0, "T", true);
    /* 'T' is a 5-wide bar on top of a 7-tall stem. */
    for (int x = 0; x < 5; x++) {
        CHECK(fb_get_pixel(&fb, x, 0));
    }
    for (int y = 0; y < 7; y++) {
        CHECK(fb_get_pixel(&fb, 2, y));
    }
    CHECK_EQ(count_lit(), 5 + 6);

    /* The second character starts one cell (6 pixels) to the right. */
    fb_clear(&fb);
    fb_text(&fb, 0, 0, " |", true);
    for (int y = 0; y < 7; y++) {
        CHECK(fb_get_pixel(&fb, FB_CHAR_WIDTH + 2, y));
    }
    CHECK_EQ(count_lit(), 7);

    /* Inverse video: dark text punched out of a lit bar. */
    fb_clear(&fb);
    fb_fill_rect(&fb, 0, 0, 6, 8, true);
    fb_text(&fb, 0, 0, "T", false);
    CHECK_EQ(count_lit(), 6 * 8 - 11);
}

static void font_is_sane(void)
{
    /* No glyph may use bit 7: that would be an 8th row, bleeding into the
     * line below. And only the space may be blank. */
    for (int c = 0; c < FONT_GLYPH_COUNT; c++) {
        int bits = 0;
        for (int col = 0; col < FONT_GLYPH_WIDTH; col++) {
            CHECK((font5x7[c][col] & 0x80) == 0);
            bits |= font5x7[c][col];
        }
        CHECK((bits == 0) == (c == 0));
    }
}

void test_framebuffer(void)
{
    pixels_land_in_the_right_bit();
    drawing_off_screen_is_harmless();
    rectangles();
    text_renders_glyphs();
    font_is_sane();
}
