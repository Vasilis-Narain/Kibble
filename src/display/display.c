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
    //uint16_t color = (data & 1u) ? 0xf800u : 0x001fu; // red/blue alternating
    uint16_t color = 0x07e0u;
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
