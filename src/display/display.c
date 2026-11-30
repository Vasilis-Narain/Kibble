/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */
#include "display_internal.h"
#include <stdint.h>

static uint16_t *fb;

// tmp naive buffer filling
void fill_buffer(uint16_t data) {
    (void)data;
    uint16_t green = 0x07e0u;
    uint16_t red = 0xf800u;
    uint16_t blue = 0x00f8u;
    uint16_t c_table[] = {green, red, blue};
    static uint32_t c_index = 0;
    uint16_t color = ((data >> 5) & 1u) ? c_table[(++c_index) & 0x3] : c_table[c_index]; // red/blue alternating
    for (uint32_t i = 0; i < FB_SIZE_16BIT; ++i) {
        fb[i] = color;
    }
}

void display_begin_frame(void) {
    fb = display_ll_begin_frame();
}

void display_end_frame(void) {
    display_ll_end_frame();
}
