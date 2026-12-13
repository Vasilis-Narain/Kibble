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
#define MAX_GAMES 20

// NOTE(vasilis): current convention, will change:
// Directory name =  Binary name = Game name
typedef struct {
    char name[FF_MAX_LFN];
    char bin_name[FF_MAX_LFN];
} KibbleGame;

// NOTE(vasilis): perhaps sd det irq could mark !initialized?
typedef struct {
    bool initialized;
    KibbleGame games[MAX_GAMES]; // store the dir names in the sd (each dir should be a game)
    uint32_t size;
} KibbleGames;

void launcher_run(void);

#endif // KIBBLE_LAUNCHER_H
