/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef KIBBLE_DISPLAY_H
#define KIBBLE_DISPLAY_H

#include <stdint.h>

#define SCREEN_WIDTH 320u
#define SCREEN_HEIGHT 240u

// TODO(vasilis): lifetime??
typedef struct {
    const uint16_t *data; // ptr to raw rbgb565 data. NOTE(vasilis): Loader should ensure data len = width x height
    uint16_t width;
    uint16_t height;
} Display_Image_t;

// display.c
void fill_buffer(uint16_t data);
void display_begin_frame(void);
void display_end_frame(void);
void display_clear_background(uint16_t color);
void display_draw_image(uint32_t x, uint32_t y, Display_Image_t image);

// display_hw.c
void display_hw_init(void);
void display_init(void);
void display_set_brightness(float brightness);
void te_irq_callback(void);

#endif // KIBBLE_DISPLAY_H
