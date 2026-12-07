/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef KIBBLE_DISPLAY_FONTS_H
#define KIBBLE_DISPLAY_FONTS_H

#include <stdint.h>

typedef struct {
    uint32_t bitmap_offset;
    uint8_t width;
    uint8_t height;
    int8_t x_offset;
    int8_t y_offset;
    uint8_t x_advance;
} Display_Glyph_t;

typedef struct {
    const uint8_t *bitmaps;
    const Display_Glyph_t *glyphs;
    uint8_t first_char;
    uint8_t last_char;
    uint8_t line_height;
    uint8_t baseline;
} Display_Font_t;

#endif // KIBBLE_DISPLAY_FONTS_H
