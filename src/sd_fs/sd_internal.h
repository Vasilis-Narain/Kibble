/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_SD_INTERNAL_H
#define KIBBLE_SD_INTERNAL_H

#include "sd.h" // IWYU pragma: keep

#include <stdbool.h>

#include "ff.h"
#define MAX_DIRS 10

// NOTE(vasilis): these two structs are internal only for now. (For the bootloader)
typedef struct {
    char name[FF_MAX_LFN];
} SD_Dir;

// NOTE(vasilis): perhaps sd det irq could mark !initialized?
typedef struct {
    bool initialized;
    SD_Dir dirs[MAX_DIRS]; // store the dir names in the sd (each dir should be a game)
    uint32_t size;
} SD_Root;

extern SD_Root sd_root;

FATFS *sd_ll_get_fs(void);

#endif // KIBBLE_SD_INTERNAL_H
