/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "sd_internal.h"

#include <stdint.h>

#include "ff.h"
#include "log.h"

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

            if (fno.fattrib & AM_DIR) { // is dir
                log_printf("<DIR> %s\r\n", fno.fname);
                ndir++;
            } else { // is a file
                log_printf("%10u %s\r\n", fno.fsize, fno.fname);
                nfile++;
            }
        }
        f_closedir(&dir);
        log_printf("%d dirs, %d files.\r\n", ndir, nfile);
    } else {
        log_printf("Failed to open \"%s\". (%u)\n", path, res);
    }
    f_unmount("");
    return res;
}
