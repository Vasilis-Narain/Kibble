/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "sd_internal.h"
#include "mem_sections.h"

#include "ff.h"

DMA_NOCACHE FATFS sd_fs;
FATFS *sd_ll_get_fs(void) {
    return &sd_fs;
}
