/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include "kibble_api.h"
#include "game_main.h"

// Linker symbols
extern uint32_t __bss_start[];
extern uint32_t __bss_end[];
extern uint32_t __image_size[];
extern uint32_t __bss_size[];

void _game_start(const KibbleApi *api);

__attribute__((section(".game_header"), used))
const KibbleGameHeader game_header = {
    .magic = KIBBLE_GAME_MAGIC,
    .version = KIBBLE_API_VERSION,
    .size = (uint32_t)__image_size,
    .bss_size = (uint32_t)__bss_size,
    .entry = _game_start,
};

void _game_start(const KibbleApi *api) {
    uint32_t *bss = (uint32_t *)__bss_start;
    while (bss < __bss_end) {
        *(bss++) = 0;
    }

    game_main(api);
}
