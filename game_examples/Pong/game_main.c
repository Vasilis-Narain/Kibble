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

#define SEGMENT_OFF_ALPHA 80u
#define SEGMENT_ON_ALPHA 255u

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
typedef struct {
    Point pos;
    uint32_t w;
    uint32_t h;
    uint8_t alpha;
} Segment;

typedef enum {
    TOP = 0,
    TOP_RIGHT,
    BOTTOM_RIGHT,
    BOTTOM,
    BOTTOM_LEFT,
    TOP_LEFT,
    MIDDLE,
    N_SEGMENTS,
} SegmentTag;

#define segment_bit(segment) (1u << (segment))

typedef struct {
    Segment segments[N_SEGMENTS];
    Point pos;
    uint8_t on; // flags
    uint8_t score;
} Number;

/* dimension formulas from: https://forum.arduino.cc/t/fast-7-segment-number-display-for-tft/296619/4 */
static void init_number(Number *number);
static void update_segment_alphas(Number *n);
static void draw_number(Number *n, uint16_t colour);

static Display_Image_t img = {
    .data = icon_l8_data,
    .width = ICON_L8_WIDTH,
    .height = ICON_L8_HEIGHT,
    .format = DISPLAY_INPUT_L8,
};

static bool rect_collision(AABB a, AABB b);

KibbleApi *api_ptr;

void game_main(const KibbleApi *api) {
    // So we dont need to pass it in every function
    api_ptr = api;

    int32_t ball_xv = -BALL_SPEED;
    int32_t ball_yv = -BALL_SPEED;

    Number player_score;
    player_score.pos.x = (SCREEN_WIDTH / 2) - (SCREEN_WIDTH / 4);
    player_score.pos.y = 30;

    Number enemy_score;
    enemy_score.pos.x = SCREEN_WIDTH - (SCREEN_WIDTH / 4);
    enemy_score.pos.y = 30;

    init_number(&player_score);
    init_number(&enemy_score);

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

        if (ball.x < player.x) {
            enemy_score.score++;
            ball.x = SCREEN_WIDTH / 2;
            ball.y = SCREEN_HEIGHT / 2;
            ball_xv = -ball_xv;
        }
        if (ball.x > enemy.x + enemy.w) {
            player_score.score++;
            ball.x = SCREEN_WIDTH / 2;
            ball.y = SCREEN_HEIGHT / 2;
            ball_xv = -ball_xv;
        }

        update_segment_alphas(&player_score);
        update_segment_alphas(&enemy_score);

        api->begin_frame();

        api->clear_background(0x0);

        api->draw_rec(player.x, player.y, player.w, player.h, 0xFFFFu, 255); // player
        api->draw_rec(enemy.x, enemy.y, enemy.w, enemy.h, 0xFFFFu, 255);     // enemy

        api->draw_rec(ball.x, ball.y, ball.w, ball.h, 0xFFFFu, 255); // ball

        // NOTE(vasilis): testin L8 CLUT blitting
        api->draw_image(100, 100, img);

        draw_number(&player_score, 0xFFFFu);
        draw_number(&enemy_score, 0xFFFFu);

        api->end_frame();
    }
}

/* dimension formulas from: https://forum.arduino.cc/t/fast-7-segment-number-display-for-tft/296619/4 */
static void init_number(Number *number) {
    uint32_t digit_s = 1;
    uint32_t pad = 1;
    uint32_t alpha = SEGMENT_OFF_ALPHA;
    uint32_t x = number->pos.x;
    uint32_t y = number->pos.y;

    uint32_t v_segment_h = 7 * digit_s;
    uint32_t v_segment_w = 2 * digit_s; // use for horizontal h
    uint32_t h_segment_w = 5 * digit_s;

    number->segments[TOP] = (Segment){
        .alpha = alpha,
        .pos = {
            .x = x + v_segment_w + pad,
            .y = 0,
        },
        .w = h_segment_w,
        .h = v_segment_w,
    };
    number->segments[TOP_RIGHT] = (Segment){
        .alpha = alpha,
        .pos = {
            .x = x + v_segment_w + h_segment_w + 2 * pad,
            .y = y + v_segment_w + pad,
        },
        .w = v_segment_w,
        .h = v_segment_h,
    };
    number->segments[BOTTOM_RIGHT] = (Segment){
        .alpha = alpha,
        .pos = {
            .x = x + v_segment_w + h_segment_w + 2 * pad,
            .y = y + 2 * v_segment_w + 3 * pad + v_segment_h,
        },
        .w = v_segment_w,
        .h = v_segment_h,
    };
    number->segments[BOTTOM] = (Segment){
        .alpha = alpha,
        .pos = {
            .x = x + v_segment_w + pad,
            .y = y + 2 * v_segment_w + 4 * pad + 2 * v_segment_h,
        },
        .w = h_segment_w,
        .h = v_segment_w,
    };
    number->segments[BOTTOM_LEFT] = (Segment){
        .alpha = alpha,
        .pos = {
            .x = 0,
            .y = y + 2 * v_segment_w + 3 * pad + v_segment_h,
        },
        .w = v_segment_w,
        .h = v_segment_h,
    };
    number->segments[TOP_LEFT] = (Segment){
        .alpha = alpha,
        .pos = {
            .x = 0,
            .y = y + v_segment_w + pad,
        },
        .w = v_segment_w,
        .h = v_segment_h,
    };
    number->segments[MIDDLE] = (Segment){
        .alpha = alpha,
        .pos = {
            .x = x + v_segment_w + pad,
            .y = y + v_segment_w + 2 * pad + v_segment_h,
        },
        .w = h_segment_w,
        .h = v_segment_w,
    };
}

static uint8_t get_segments_on_flag(uint32_t score) {
    uint8_t res;
    switch (score) {
    case 0:
        res = segment_bit(TOP) | segment_bit(TOP_RIGHT) | segment_bit(BOTTOM_RIGHT) | segment_bit(BOTTOM) | segment_bit(BOTTOM_LEFT) | segment_bit(TOP_LEFT);
        break;
    case 1:
        res = segment_bit(TOP_RIGHT) | segment_bit(BOTTOM_RIGHT);
        break;
    case 2:
        res = segment_bit(TOP) | segment_bit(TOP_RIGHT) | segment_bit(MIDDLE) | segment_bit(BOTTOM_LEFT) | segment_bit(BOTTOM);
        break;
    case 3:
        res = segment_bit(TOP) | segment_bit(TOP_RIGHT) | segment_bit(MIDDLE) | segment_bit(BOTTOM_RIGHT) | segment_bit(BOTTOM);
        break;
    case 4:
        res = segment_bit(TOP_LEFT) | segment_bit(TOP_RIGHT) | segment_bit(MIDDLE) | segment_bit(BOTTOM_RIGHT);
        break;
    case 5:
        res = segment_bit(TOP_LEFT) | segment_bit(TOP) | segment_bit(MIDDLE) | segment_bit(BOTTOM_RIGHT) | segment_bit(BOTTOM);
        break;
    case 6:
        res = segment_bit(TOP_LEFT) | segment_bit(TOP) | segment_bit(MIDDLE) | segment_bit(BOTTOM_RIGHT) | segment_bit(BOTTOM) | segment_bit(BOTTOM_LEFT);
        break;
    case 7:
        res = segment_bit(TOP_RIGHT) | segment_bit(TOP) | segment_bit(BOTTOM_RIGHT);
        break;
    case 8:
        res = 0xFF;
        break;
    case 9:
        res = segment_bit(TOP) | segment_bit(TOP_RIGHT) | segment_bit(TOP_LEFT) | segment_bit(MIDDLE) | segment_bit(BOTTOM_RIGHT);
        break;
    default:
        break;
    }
}

static void update_segment_alphas(Number *n) {
    uint8_t on_flags = get_segments_on_flag(n->score);
    for (uint32_t i = 0; i < N_SEGMENTS; ++i) {
        if (on_flags & (1u << i)) {
            n->segments[i].alpha = SEGMENT_ON_ALPHA;
        } else {
            n->segments[i].alpha = SEGMENT_OFF_ALPHA;
        }
    }
}

static void draw_number(Number *n, uint16_t colour) {
    for (uint32_t i = 0; i < N_SEGMENTS; ++i) {
        Segment *s = &n->segments[i];
        api_ptr->draw_rec(s->pos.x, s->pos.y, s->w, s->h, colour, s->alpha); // player
    }
}

static bool rect_collision(AABB a, AABB b) {
    if (a.max.x < b.min.x || a.min.x > b.max.x) return false;
    if (a.max.y < b.min.y || a.min.y > b.max.y) return false;

    return true;
}
