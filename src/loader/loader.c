/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "loader.h"

// NOTE(vasilis): just to keep one file for now
#include "../../game_examples/Pong/kibble_api.h"

#include <stdint.h>

#include "display.h"
#include "ff.h"

extern uint32_t _game_start[];
extern uint32_t _game_end[];

static const KibbleApi api = {
    .version = 1,
    .begin_frame = display_begin_frame,
    .end_frame = display_end_frame,
    .clear_background = display_clear_background,
    .draw_rec = display_draw_rec,
};

const KibbleGameHeader *header = (const KibbleGameHeader *)_game_start;
const uint8_t *game = (const uint8_t *)_game_start + sizeof(KibbleGameHeader);

FRESULT loader_call_game(void) {
    FRESULT res;
    FIL fil;

    res = f_open(&fil, "/Pong/pong.bin", FA_READ);
    if (res != FR_OK) return res;

    UINT bytes_read;
    res = f_read(&fil, (void *)header, sizeof(*header), &bytes_read);
    if (res != FR_OK) return res;

    bytes_read = 0;
    res = f_read(&fil, (void *)game, header->size, &bytes_read);

    header->entry(&api);

    return FR_OK;
}
