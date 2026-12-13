/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef KIBBLE_DISPLAY_H
#define KIBBLE_DISPLAY_H

#include <stdint.h>
#include "display_fonts.h"

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240

typedef enum {
    DISPLAY_INPUT_ARGB4444,
    DISPLAY_INPUT_RGB565,
} Display_Image_Format;

// TODO(vasilis): lifetime??
typedef struct {
    const uint16_t *data; // ptr to raw arbgb444 data. NOTE(vasilis): Loader should ensure data len = width x height
    uint16_t width;
    uint16_t height;
    Display_Image_Format format;
} Display_Image_t;

typedef struct {
    int32_t width;
    int32_t height;
} Display_Text_Size;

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
void display_hw_init(void);
void display_init(void);
void display_set_brightness(float brightness);
void te_irq_callback(void);

#endif // KIBBLE_DISPLAY_H
