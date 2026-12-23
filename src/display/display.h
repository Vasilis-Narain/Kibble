/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef KIBBLE_DISPLAY_H
#define KIBBLE_DISPLAY_H

#include <stdint.h>
#include "display_fonts.h"
#include "kibble_api.h"

// display.c
void fill_buffer(uint16_t data);
void display_begin_frame(void);
void display_end_frame(void);
void display_clear_background(uint16_t colour);
void display_draw_image(int32_t x, int32_t y, Display_Image_t image);
void display_draw_text(int32_t x, int32_t y, const char *str, const Display_Font_t *font, uint16_t colour, uint8_t alpha);
Display_Text_Size display_measure_text(const char *str, const Display_Font_t *font);
void display_draw_rec(int32_t x, int32_t y, uint32_t w, uint32_t h, uint16_t c, uint8_t alpha);

// display_hw.c
void display_wait_idle(void);
void display_hw_init(void);
void display_init(void);
void display_set_brightness(float brightness);
void te_irq_callback(void);
void display_claim_caller(void);

// tmp
void display_dma2d_ll_set_clut(const uint32_t *clut, uint32_t size);

#endif // KIBBLE_DISPLAY_H
