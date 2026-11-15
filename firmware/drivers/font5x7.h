/*
 * font5x7.h - a classic 5x7 pixel font for printable ASCII (' ' to '~').
 *
 * Each character is 5 bytes, one per COLUMN, left to right. Within a byte,
 * bit 0 is the TOP pixel and bit 6 the bottom one. For example 'T':
 *
 *     0x01 0x01 0x7F 0x01 0x01        #####
 *                                     ..#..
 *     column 2 is 0x7F = all seven    ..#..
 *     pixels lit: the vertical        ..#..
 *     stroke. The others are 0x01     ..#..
 *     = top pixel only: the bar.      ..#..
 *                                     ..#..
 *
 * Run the host tool `ui_preview --font` to see every glyph (docs/07).
 */
#ifndef FONT5X7_H
#define FONT5X7_H

#include <stdint.h>

#define FONT_GLYPH_WIDTH  5
#define FONT_GLYPH_HEIGHT 7
#define FONT_FIRST_CHAR   ' '
#define FONT_LAST_CHAR    '~'
#define FONT_GLYPH_COUNT  (FONT_LAST_CHAR - FONT_FIRST_CHAR + 1)

extern const uint8_t font5x7[FONT_GLYPH_COUNT][FONT_GLYPH_WIDTH];

#endif /* FONT5X7_H */
