/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include "kibble_api.h"
#include "game_main.h"

extern uint32_t __bss_start[];
extern uint32_t __bss_end[];

#define GAME_MAGIC 0x4D47424Bu // NOTE(vasilis): "KBGM" in memory
#define API_VERSION 1u

void _game_start(const KibbleApi *api);

__attribute__((section(".game_header"), used))
const KibbleGameHeader game_header = {
    .magic = GAME_MAGIC,
    .version = API_VERSION,
    .size = 10000, // some big number for now
    .entry = _game_start,
};

void _game_start(const KibbleApi *api) {
    uint32_t *bss = (uint32_t *)__bss_start;
    while (bss++ <= __bss_end) *bss = 0;

    game_main(api);
}
