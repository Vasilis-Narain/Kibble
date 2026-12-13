/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_LOADER_H
#define KIBBLE_LOADER_H

// NOTE(vasilis): just to keep one file for now
#include "../../game_examples/Pong/kibble_api.h"

#include "launcher.h"

#include "ff.h"

FRESULT loader_call_game(const KibbleGame *game);

#endif // KIBBLE_LOADER_H
