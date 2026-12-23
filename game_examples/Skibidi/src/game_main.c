/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "game_main.h"

#include <stdint.h>
#include <stdbool.h>

static const KibbleApi *api_ptr;

uint32_t palette[256];
uint8_t mc_back_buffer[1024 * 3];
Display_Image_t mc_desc;

void game_main(const KibbleApi *api) {
    // So we dont need to pass it in every function
    api_ptr = api;

    // Zughy-32 palette from aseprite default palettes
    api->load_kbpal("/Skibidi/Assets/zughy-32.kbpal", palette);
    api->set_clut(palette, sizeof(palette) / sizeof(*palette));

    api->load_kbim("/Skibidi/Assets/mc.kbim", mc_back_buffer, &mc_desc);

    while (!api->game_should_close()) {
        api->input_poll();

        if (api->is_key_pressed(INPUT_A)) {
            api->close_game();
        }

        int32_t joy_x = (int32_t)(api->get_joy_axis_movement(AXIS_X) * 100);
        int32_t joy_y = (int32_t)(api->get_joy_axis_movement(AXIS_Y) * 100);

        api->begin_frame();

        api->clear_background(0x0);

        api->draw_image(150, 150, mc_desc);

        api->end_frame();
    }
}
