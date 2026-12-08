/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_SD_INTERNAL_H
#define KIBBLE_SD_INTERNAL_H

#include "sd.h"

#include <stdint.h>

#include "ff.h"

FATFS *sd_ll_get_fs(void);

#endif // KIBBLE_SD_INTERNAL_H
