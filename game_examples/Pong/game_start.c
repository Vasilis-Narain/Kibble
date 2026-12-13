/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdint.h>
#include "kibble_api.h"

extern uint32_t __bss_start[];
extern uint32_t __bss_end[];

#define GAME_MAGIC 0x4D47424Bu // NOTE(vasilis): "KBGM" in memory
#define API_VERSION 1u

void game_main(const KibbleApi *api);
void _game_start(const KibbleApi *api);

typedef struct {
    uint32_t magic;
    uint32_t version;
    void (*entry)(const KibbleApi *api);
} KibbleGameHeader;

__attribute__((section(".game_header"), used))
const KibbleGameHeader game_header = {
    .magic = GAME_MAGIC,
    .version = API_VERSION,
    .entry = _game_start,
};

void _game_start(const KibbleApi *api) {
    game_main(api);
}
