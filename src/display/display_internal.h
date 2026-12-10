
/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef KIBBLE_DISPLAY_INTERNAL_H
#define KIBBLE_DISPLAY_INTERNAL_H

#include "display.h"
#include "display_fonts.h"

#include <stdbool.h>

#define FB_SIZE_16BIT (SCREEN_WIDTH * SCREEN_HEIGHT)

typedef struct {
    uint32_t dst_x;
    uint32_t dst_y;
    uint32_t visible_w;
    uint32_t visible_h;
    uint32_t skip_left;
    uint32_t skip_top;
} Display_Clip_Rect;

void display_dma2d_ll_fill_rec(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t color);
uint16_t *display_ll_begin_frame(void);
void display_ll_end_frame(void);
uint32_t display_ll_fb_index_from_xy(uint32_t x, uint32_t y);

void display_dma2d_ll_blit(const uint16_t *src, uint32_t src_h, Display_Clip_Rect clipped, Display_Image_Format input_mode);
void display_dma2d_ll_blend_a8(const uint8_t *src, uint32_t src_h, Display_Clip_Rect clipped, uint16_t colour);

#endif // KIBBLE_DISPLAY_INTERNAL_H
