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
#define FB_SIZE_16BIT (SCREEN_WIDTH * SCREEN_HEIGHT)

// display.c
void fill_buffer(uint16_t data);
void display_begin_frame(void);
void display_end_frame(void);

// display_hw.c
void display_hw_init(void);
void display_init(void);
void display_set_brightness(float brightness);
void te_irq_callback(void);

#endif // KIBBLE_DISPLAY_H
