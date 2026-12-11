/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */
#include "display_internal.h"

#include <stdint.h>
#include <stdio.h>

#define RGB565_RED 0xF800u
#define RGB565_GREEN 0x07E0u
#define RGB565_BLUE 0x001Fu
#define RGB565_CYAN 0x07FFu
#define RGB565_MAGENTA 0xF81Fu
#define RGB565_YELLOW 0xFFE0u
#define RGB565_WHITE 0xFFFFu
#define RGB565_BLACK 0x0000u

void display_begin_frame(void) {
    (void)display_ll_begin_frame();
}

void display_end_frame(void) {
    display_ll_end_frame();
}

void display_clear_background(uint16_t color) {
    Display_Clip_Rect result = {
        .visible_w = SCREEN_WIDTH,
        .visible_h = SCREEN_HEIGHT,
        .src_h = SCREEN_HEIGHT,
    };
    display_dma2d_ll_fill_rec(result, color);
}

static Display_Clip_Rect display_clip_src(int32_t x, int32_t y, int32_t w, int32_t h) {
    int32_t skip_left = 0;
    int32_t dst_x = x;
    int32_t skip_top = 0;
    int32_t dst_y = y;
    if (x < 0) {
        skip_left = -x;
        dst_x = 0;
    }
    if (y < 0) {
        skip_top = -y;
        dst_y = 0;
    }
    int32_t visible_w = w - skip_left;
    int32_t visible_h = h - skip_top;
    if (dst_x + visible_w > SCREEN_WIDTH) {
        visible_w = SCREEN_WIDTH - dst_x;
    }
    if (dst_y + visible_h > SCREEN_HEIGHT) {
        visible_h = SCREEN_HEIGHT - dst_y;
    }

    if (visible_h <= 0 || visible_w <= 0) return (Display_Clip_Rect){0};

    Display_Clip_Rect result = {
        .dst_x = dst_x,
        .dst_y = dst_y,
        .skip_left = skip_left,
        .skip_top = skip_top,
        .visible_h = visible_h,
        .visible_w = visible_w,
        .src_h = h,
    };

    return result;
}

// NOTE(vasilis): with blend == true, colour c is treated as ARGB4444
void display_draw_rec(int32_t x, int32_t y, uint32_t w, uint32_t h, uint16_t c, uint8_t alpha) {
    if (x >= SCREEN_WIDTH || y >= SCREEN_HEIGHT || (x + w) <= 0 || (y + h) <= 0) {
        return; // not visible
    }
    Display_Clip_Rect clipped = display_clip_src(x, y, w, h);
    if (clipped.visible_w == 0) return;
    if (alpha == 255) {
        display_dma2d_ll_fill_rec(clipped, c);
    } else {
        display_dma2d_ll_blend_a8(NULL, clipped, c, alpha);
    }
}

void display_draw_image(int32_t x, int32_t y, Display_Image_t image) {
    if (x >= SCREEN_WIDTH || y >= SCREEN_HEIGHT || (x + image.width) <= 0 || (y + image.height) <= 0) {
        return; // not visible
    }
    Display_Clip_Rect clipped = display_clip_src(x, y, image.width, image.height);
    display_dma2d_ll_blit(image.data, clipped, image.format);
}

// TODO(vasilis): bounds check on c
static inline const Display_Glyph_t *display_get_glyph(const char c, const Display_Font_t *font) {
    return &font->glyphs[c - 32];
}

Display_Text_Size display_measure_text(const char *str, const Display_Font_t *font) {
    int32_t cursor_x = 0;
    int32_t nlines = 1;
    int32_t max_cursor_x = 0;

    Display_Text_Size result;

    for (char c = *str; c != '\0'; c = *(++str)) {
        if (c == '\n') {
            if (cursor_x > max_cursor_x) max_cursor_x = cursor_x;
            cursor_x = 0;
            ++nlines;
            continue;
        }
        const Display_Glyph_t *glyph = display_get_glyph(c, font);
        cursor_x += glyph->x_advance;
    }
    if (cursor_x > max_cursor_x) max_cursor_x = cursor_x;
    result.height = nlines * font->line_height;
    result.width = max_cursor_x;
    return result;
}

void display_draw_text(int32_t x, int32_t y, const char *str, const Display_Font_t *font, uint16_t colour, uint8_t alpha) {
    if (x >= SCREEN_WIDTH || y >= SCREEN_HEIGHT) return;

    int32_t cursor_x = x;
    int32_t cursor_y = y;

    char c = *str;
    while (c != '\0') {
        if (c == '\n') {
            cursor_x = x;
            cursor_y += font->line_height;
            if (cursor_y >= SCREEN_HEIGHT) return; // all further lines are also off screen
            goto gonext;
        }

        const Display_Glyph_t *glyph = display_get_glyph(c, font);

        if (glyph->width == 0 || glyph->height == 0) goto advance; // is a space

        Display_Clip_Rect clipped = display_clip_src(cursor_x + glyph->x_offset, cursor_y + glyph->y_offset, glyph->width, glyph->height);

        if (clipped.visible_w == 0) goto advance;

        display_dma2d_ll_blend_a8(&font->bitmaps[glyph->bitmap_offset], clipped, colour, alpha);

    advance:
        cursor_x += glyph->x_advance;
        if (cursor_x >= SCREEN_WIDTH) {
            for (;;) {
                c = *(++str);
                if (c == '\n') break;
                if (c == '\0') return;
            }
            cursor_x = x;
            cursor_y += font->line_height;
            if (cursor_y >= SCREEN_HEIGHT) return;
        }

    gonext:
        c = *(++str);
    }
}

#if 0
// Test card: bars, gradients, checkerboard, corners, border, moving bar.
void fill_buffer(uint16_t frame) {
    static const uint16_t bars[8] = {RGB565_RED, RGB565_GREEN, RGB565_BLUE, RGB565_CYAN,
        RGB565_MAGENTA, RGB565_YELLOW, RGB565_WHITE, RGB565_BLACK};
    const uint32_t W = SCREEN_WIDTH;
    const uint32_t H = SCREEN_HEIGHT;

    // colour bars (y 0..79): colour order / byte swap
    for (uint32_t i = 0; i < 8; ++i) {
        display_draw_rec(i * (W / 8), 0, W / 8, 80, bars[i]);
    }

    // gradients (y 80..139): one per channel, stuck/swapped data lines
    for (uint32_t x = 0; x < W; ++x) {
        uint16_t r = (uint16_t)((x * 32u / W) << 11);
        uint16_t g = (uint16_t)((x * 64u / W) << 5);
        uint16_t b = (uint16_t)(x * 32u / W);
        for (uint32_t y = 80; y < 100; ++y)
            fb[display_ll_fb_index_from_xy(x, y)] = r;
        for (uint32_t y = 100; y < 120; ++y)
            fb[display_ll_fb_index_from_xy(x, y)] = g;
        for (uint32_t y = 120; y < 140; ++y)
            fb[display_ll_fb_index_from_xy(x, y)] = b;
    }

    // 1-pixel checkerboard (y 140..239): bus timing / signal integrity
    for (uint32_t y = 140; y < H; ++y) {
        for (uint32_t x = 0; x < W; ++x) {
            fb[display_ll_fb_index_from_xy(x, y)] = ((x ^ y) & 1u) ? RGB565_WHITE : RGB565_BLACK;
        }
    }

    // corner markers: orientation / mirroring
    display_draw_rec(0, 0, 16, 16, RGB565_RED);
    display_draw_rec(W - 16, 0, 16, 16, RGB565_GREEN);
    display_draw_rec(0, H - 16, 16, 16, RGB565_BLUE);
    display_draw_rec(W - 16, H - 16, 16, 16, RGB565_WHITE);

    // 1-pixel border: window offset / off-by-one
    display_draw_rec(0, 0, W, 1, RGB565_WHITE);
    display_draw_rec(0, H - 1, W, 1, RGB565_WHITE);
    display_draw_rec(0, 0, 1, H, RGB565_WHITE);
    display_draw_rec(W - 1, 0, 1, H, RGB565_WHITE);

    // moving vertical bar: tearing / frame pacing
    display_draw_rec((frame * 2u) % (W - 4), 0, 4, H, RGB565_YELLOW);
}
#endif
