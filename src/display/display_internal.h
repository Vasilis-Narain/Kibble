
/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef KIBBLE_DISPLAY_INTERNAL_H
#define KIBBLE_DISPLAY_INTERNAL_H

#include "display.h"

uint16_t *display_ll_begin_frame(void);
void display_ll_end_frame(void);

#endif // KIBBLE_DISPLAY_INTERNAL_H
