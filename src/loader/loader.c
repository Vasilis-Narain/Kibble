/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "loader.h"

// NOTE(vasilis): just to keep one file for now
#include "../../game_examples/Pong/kibble_api.h"

#include <stdint.h>
#include <stdio.h>
#include "stm32h7a3xxq.h"

#include "ff.h"
#include "display.h"
#include "launcher.h"
#include "log.h"

extern uint32_t _game_start[];
extern uint32_t _game_end[];

static const KibbleApi api = {
    .version = 1,
    .begin_frame = display_begin_frame,
    .end_frame = display_end_frame,
    .clear_background = display_clear_background,
    .draw_rec = display_draw_rec,
};

static uint8_t *game_dst = (uint8_t *)_game_start;

#define PATH_BUFF_MAX_SIZE (FF_MAX_LFN * 2 + 7) // 7: //.bin\0

FRESULT loader_call_game(KibbleGame game) {
    FRESULT res;
    FIL fil;
    int32_t size = 0;

    int32_t n = snprintf(NULL, size, "/%s/%s.bin", game.name, game.name);
    if (n < 0) {
        LOG("spooky string stuff\r\n");
        return FR_INT_ERR;
    }
    size = n + 1;
    char buff[size];
    n = snprintf(buff, size, "/%s/%s.bin", game.name, game.name);

    res = f_open(&fil, (const char *)buff, FA_READ);
    if (res != FR_OK) return res;

    UINT bytes_read;
    res = f_read(&fil, game_dst, 1000, &bytes_read);
    if (res != FR_OK) return res;
    const KibbleGameHeader *header = (const KibbleGameHeader *)game_dst;

    SCB_CleanDCache_by_Addr((uint32_t *)game_dst, bytes_read);
    SCB_InvalidateICache();
    __DSB();

    header->entry(&api);

    return FR_OK;
}
