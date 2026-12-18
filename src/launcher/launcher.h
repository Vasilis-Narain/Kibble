/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

// UI functions for Launcher UI.
#ifndef KIBBLE_LAUNCHER_H
#define KIBBLE_LAUNCHER_H

#include "ff.h"
#include "kibble_api.h"

#include <stdbool.h>
#define MAX_GAMES 20
#define ICON_MAX_W 48
#define ICON_MAX_H 48

// NOTE(vasilis): current convention, will change:
// Directory name =  Binary name = Game name
typedef struct {
    char name[FF_MAX_LFN];
    char bin_name[FF_MAX_LFN];
    bool has_icon;
    uint32_t icon_clut[256];
    uint8_t icon_pixels[ICON_MAX_W * ICON_MAX_H];
    Display_Image_t icon;
} KibbleGame;

// NOTE(vasilis): perhaps sd det irq could mark !initialized?
typedef struct {
    bool initialized;
    KibbleGame games[MAX_GAMES]; // store the dir names in the sd (each dir should be a game)
    uint32_t size;
} KibbleGames;

void launcher_run(void);

#endif // KIBBLE_LAUNCHER_H
