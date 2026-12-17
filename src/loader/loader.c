/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "loader.h"

#include "kibble_api.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "stm32h7a3xxq.h"

#include "ff.h"
#include "display.h"
#include "launcher.h"
#include "input.h"

// Linker symbols
extern uint32_t _game_start[];
extern uint32_t _game_end[];
extern uint32_t _game_section_size[];

static const KibbleApi api = {
    .version = 1,

    // Input
    .input_poll = input_poll,
    .is_key_pressed = input_is_key_pressed,
    .get_joy_axis_movement = input_get_joy_axis_movement,

    // Game ctrl
    .game_should_close = loader_game_should_close,
    .close_game = loader_close_game,

    // Drawing
    .begin_frame = display_begin_frame,
    .end_frame = display_end_frame,
    .clear_background = display_clear_background,
    .draw_rec = display_draw_rec,
    .draw_image = display_draw_image,
    .set_clut = display_dma2d_ll_set_clut,
};

static uint8_t *game_dst = (uint8_t *)_game_start;

#define PATH_BUFF_MAX_SIZE (FF_MAX_LFN * 2 + 3) // 3 chars: "//\0"
static char path[PATH_BUFF_MAX_SIZE];

static volatile bool game_closed = true;

void loader_close_game(void) {
    game_closed = true;
}

bool loader_game_should_close(void) {
    return game_closed;
}

static FIL fil;

FRESULT loader_call_game(const KibbleGame *game) {
    FRESULT res;

    int32_t n = snprintf(path, sizeof(path), "/%s/%s", game->name, game->bin_name);
    if (n < 0 || n >= (int32_t)sizeof(path)) {
        return FR_INVALID_NAME;
    }

    res = f_open(&fil, (const char *)path, FA_READ);
    if (res != FR_OK) return res;

    // NOTE(vasilis): Who said we can't have 0 initialised memory?
    memset(game_dst, 0, (uint32_t)_game_section_size);

    UINT bytes_read;
    res = f_read(&fil, game_dst, (uint32_t)_game_section_size, &bytes_read);
    if (res != FR_OK) return res;

    res = f_close(&fil);
    if (res != FR_OK) return res;

    const KibbleGameHeader *header = (const KibbleGameHeader *)game_dst;

    SCB_CleanDCache_by_Addr((uint32_t *)game_dst, bytes_read);

    if (header->magic == KIBBLE_GAME_MAGIC && header->version == KIBBLE_API_VERSION) {

        game_closed = false;
        SCB_InvalidateICache();
        header->entry(&api);

        // NOTE(vasilis): not strictly necessary (helps me sleep at night)
        memset(game_dst, 0, (uint32_t)_game_section_size);

        return FR_OK;
    }

    // NOTE(vasilis): this means api version mismatch or bad magic
    return FR_INVALID_PARAMETER;
}
