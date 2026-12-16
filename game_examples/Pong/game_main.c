/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "game_main.h"

#include <stdint.h>
#include <stdbool.h>

#include "icon_l8.h"

#define PLAYER_WIDTH 10
#define PLAYER_HEIGHT 50
#define SPEED 5
#define BALL_SPEED 2

#define BALL_WIDTH 16
#define BALL_HEIGHT 16

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} Rect;

typedef struct {
    int32_t x;
    int32_t y;
} Point;

typedef struct {
    Point min;
    Point max;
} AABB;

static Display_Image_t img = {
    .data = icon_l8_data,
    .width = ICON_L8_WIDTH,
    .height = ICON_L8_HEIGHT,
    .format = DISPLAY_INPUT_L8,
};

static bool rect_collision(AABB a, AABB b);

void game_main(const KibbleApi *api) {
    int32_t ball_xv = -BALL_SPEED;
    int32_t ball_yv = -BALL_SPEED;

    Rect player = {
        .x = 30,
        .y = 30,
        .w = PLAYER_WIDTH,
        .h = PLAYER_HEIGHT,
    };
    Rect enemy = {
        .x = SCREEN_WIDTH - player.x,
        .y = player.y,
        .w = PLAYER_WIDTH,
        .h = PLAYER_HEIGHT,
    };
    Rect ball = {
        .x = SCREEN_WIDTH / 2,
        .y = SCREEN_HEIGHT / 2,
        .w = BALL_WIDTH,
        .h = BALL_HEIGHT,
    };

    api->set_clut(icon_l8_clut, 255);

    while (!api->game_should_close()) {
        api->input_poll();

        if (api->is_key_pressed(INPUT_A)) {
            api->close_game();
        }

        // int32_t joy_x = (int32_t)(api->get_joy_axis_movement(AXIS_X) * 100);
        int32_t joy_y = (int32_t)(api->get_joy_axis_movement(AXIS_Y) * 100);

        if (joy_y > 5) {
            player.y -= SPEED;
        } else if (joy_y < -5) {
            player.y += SPEED;
        }

        ball.x += ball_xv;
        ball.y += ball_yv;

        AABB player_aabb = {
            .min = {
                .x = player.x,
                .y = player.y,
            },
            .max = {
                .x = player.x + player.w,
                .y = player.y + player.h,
            },
        };

        AABB enemy_aabb = {
            .min = {
                .x = enemy.x,
                .y = enemy.y,
            },
            .max = {
                .x = enemy.x + enemy.w,
                .y = enemy.y + enemy.h,
            },
        };

        AABB ball_aabb = {
            .min = {
                .x = ball.x,
                .y = ball.y,
            },
            .max = {
                .x = ball.x + ball.w,
                .y = ball.y + ball.h,
            },
        };

        if (rect_collision(player_aabb, ball_aabb)) {
            ball_xv = -ball_xv;
        }
        if (rect_collision(enemy_aabb, ball_aabb)) {
            ball_xv = -ball_xv;
        }
        if (ball.y < 0) {
            ball_yv = -ball_yv;
        }
        if (ball.y + ball.h >= SCREEN_HEIGHT) {
            ball_yv = -ball_yv;
        }

        if (ball.y > enemy.y) {
            enemy.y += SPEED;
        }
        if (ball.y < enemy.y) {
            enemy.y -= SPEED;
        }

        api->begin_frame();

        api->clear_background(0x0);

        api->draw_rec(player.x, player.y, player.w, player.h, 0xFFFFu, 255); // player
        api->draw_rec(enemy.x, enemy.y, enemy.w, enemy.h, 0xFFFFu, 255);     // enemy

        api->draw_rec(ball.x, ball.y, ball.w, ball.h, 0xFFFFu, 255); // ball
        api->draw_image(100, 100, img);

        api->end_frame();
    }
}

static bool rect_collision(AABB a, AABB b) {
    if (a.max.x < b.min.x || a.min.x > b.max.x) return false;
    if (a.max.y < b.min.y || a.min.y > b.max.y) return false;

    return true;
}
