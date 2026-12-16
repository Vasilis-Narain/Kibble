/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_LOADER_H
#define KIBBLE_LOADER_H

#include "kibble_api.h"

#include "launcher.h"

#include "ff.h"

void loader_close_game(void);
bool loader_game_should_close(void);
FRESULT loader_call_game(const KibbleGame *game);

#endif // KIBBLE_LOADER_H
