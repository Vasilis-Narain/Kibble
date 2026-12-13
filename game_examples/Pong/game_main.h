/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef GAME_MAIN_H
#define GAME_MAIN_H

#define GAME_MAGIC 0x4D47424Bu // NOTE(vasilis): "KBGM" in memory
#define API_VERSION 1u

#include "kibble_api.h"
void game_main(const KibbleApi *api);

#endif // GAME_MAIN_H
