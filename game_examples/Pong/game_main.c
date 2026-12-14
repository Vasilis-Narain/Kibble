/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "game_main.h"

void game_main(const KibbleApi *api) {
    while (!api->game_should_close()) {
        api->input_poll();
        if (api->is_key_pressed(INPUT_A)) {
            api->close_game();
        }

        api->begin_frame();
        api->clear_background(0xFFFF);
        api->draw_rec(50, 50, 40, 40, 0x0u, 255); // draw black square
        api->end_frame();
    }
}
