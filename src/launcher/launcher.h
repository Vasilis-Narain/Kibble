/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

// UI functions for Launcher UI.
#ifndef KIBBLE_LAUNCHER_H
#define KIBBLE_LAUNCHER_H

#include "ff.h"

#include <stdbool.h>
#define MAX_GAMES 10

// NOTE(vasilis): these two structs are internal only for now. (For the launcher ui)
typedef struct {
    char name[FF_MAX_LFN];
} Game;

// NOTE(vasilis): perhaps sd det irq could mark !initialized?
typedef struct {
    bool initialized;
    Game games[MAX_GAMES]; // store the dir names in the sd (each dir should be a game)
    uint32_t size;
} Games;

void launcher_init(void);
FRESULT launcher_index_games(const char *path);
void launcher_print_games(void);

#endif // KIBBLE_LAUNCHER_H
