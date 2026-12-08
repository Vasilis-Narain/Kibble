/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_SD_H
#define KIBBLE_SD_H

#include "ff.h"

// sd det irq callback
void sd_det_irq_callback(void);
FRESULT sd_list_dir(const char *path);
void sd_print_top_level_dirs(void); // testing

#endif /* KIBBLE_SD_H */
