/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "sd_internal.h"

#include <stdint.h>
#include <string.h>

#include "ff.h"
#include "log.h"

SD_Root sd_root;

// list dir contents
FRESULT sd_list_dir(const char *path) {
    FATFS *fs = sd_ll_get_fs();
    FRESULT res;
    DIR dir;
    FILINFO fno;
    int32_t nfile;
    int32_t ndir;

    res = f_mount(fs, "", 1);

    if (res != FR_OK) {
        return res;
    }

    res = f_opendir(&dir, path);

    if (res == FR_OK) { // open dir
        nfile = 0;
        ndir = 0;
        for (;;) {
            res = f_readdir(&dir, &fno); // read dir item

            if (fno.fname[0] == 0) break; // error or end

            if (!(fno.fattrib & AM_SYS)) {
                if (fno.fattrib & AM_DIR) { // is dir
                    strncpy((char *)sd_root.dirs[ndir].name, fno.fname, FF_MAX_LFN);
                    sd_root.dirs[ndir].name[FF_MAX_LFN - 1] = '\0'; // always make  sure its null terminated
                    ndir++;
                } else { // is a file
                    log_printf("%10u %s\r\n", fno.fsize, fno.fname);
                    nfile++;
                }
            }
        }
        f_closedir(&dir);
        LOG("%d dirs, %d files.\r\n", ndir, nfile);
        sd_root.size = ndir;
        sd_root.initialized = true;
    } else {
        LOG("Failed to open \"%s\". (%u)\n", path, res);
    }
    f_unmount("");

    return res;
}

void sd_print_top_level_dirs(void) {
    if (!sd_root.initialized) return;

    for (uint32_t i = 0; i < sd_root.size; ++i) {
        log_printf("Game [%u]: %s\r\n", i, sd_root.dirs[i].name);
    }
}
