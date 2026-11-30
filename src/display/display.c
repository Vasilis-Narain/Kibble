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
    for (uint32_t i = 0; i < FB_SIZE_16BIT; ++i) {
        fb[i] = i + data;
    }
}

void display_begin_frame(void) {
    fb = display_ll_begin_frame();
}

void display_end_frame(void) {
    display_ll_end_frame();
}
