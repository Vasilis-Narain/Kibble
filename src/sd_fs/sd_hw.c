/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "sd.h"
#include "mem_sections.h"

#include "ff.h"

DMA_NOCACHE FATFS sd_fs;

FRESULT sd_init(void) {
    return f_mount(&sd_fs, "", 1);
}
