/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "launcher.h"
#include <stdint.h>
#include <string.h>

#include "ff.h"
#include "log.h"

// NOTE(vasilis): remember to make this static
Games games;

void launcher_init(void) {
    if (!games.initialized) {
        launcher_index_games("/");
    }
}

// list dir contents
FRESULT launcher_index_games(const char *path) {
    FRESULT res;
    DIR dir;
    FILINFO fno;
    int32_t nfile;
    int32_t ndir;

    res = f_opendir(&dir, path);

    if (res == FR_OK) { // open dir
        nfile = 0;
        ndir = 0;
        for (;;) {
            res = f_readdir(&dir, &fno); // read dir item

            if (fno.fname[0] == 0) break; // error or end

            if (!(fno.fattrib & AM_SYS)) {  // skip bs
                if (fno.fattrib & AM_DIR) { // is dir
                    strncpy((char *)games.games[ndir].name, fno.fname, FF_MAX_LFN);
                    games.games[ndir].name[FF_MAX_LFN - 1] = '\0'; // always make  sure its null terminated
                    ndir++;
                } else { // is a file
                    log_printf("%10u %s\r\n", fno.fsize, fno.fname);
                    nfile++;
                }
            }
        }
        f_closedir(&dir);
        LOG("%d dirs, %d files.\r\n", ndir, nfile);
        games.size = ndir;
        games.initialized = true;
    } else {
        LOG("Failed to open \"%s\". (%u)\n", path, res);
    }

    return res;
}

void launcher_print_games(void) {
    if (!games.initialized) return;

    for (uint32_t i = 0; i < games.size; ++i) {
        log_printf("Game [%u]: %s\r\n", i, games.games[i].name);
    }
}
