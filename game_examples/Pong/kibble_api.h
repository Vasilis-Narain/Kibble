/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_API_H
#define KIBBLE_API_H

#include <stdint.h>

typedef struct {
    // function pointers
    uint32_t version;

    // NOTE(vasilis): start simple
    void (*begin_frame)(void);
    void (*end_frame)(void);
    void (*clear_background)(uint16_t colour);
    void (*draw_rec)(int32_t x, int32_t y, uint32_t w, uint32_t h, uint16_t colour, uint8_t alpha);
} KibbleApi;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t size; // in uint8_t's
    void (*entry)(const KibbleApi *api);
} KibbleGameHeader;

#endif // KIBBLE_API_H
