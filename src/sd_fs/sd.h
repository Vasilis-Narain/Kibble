/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_SD_H
#define KIBBLE_SD_H

#include "ff.h"

FRESULT sd_init(void);
void sd_det_irq_callback(void);

#endif /* KIBBLE_SD_H */
