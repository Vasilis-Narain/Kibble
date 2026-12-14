/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_INPUT_H
#define KIBBLE_INPUT_H

#include <stdint.h>
#include <stdbool.h>
#include <assert.h>

#include "kibble_api.h"

// Application api
void input_joystick_init(void);
void input_poll(void);
void input_adc_register_centres(uint16_t x, uint16_t y);
void input_calculate_centres(bool recalibrate);

// Raylib style userland api
bool input_is_key_down(BtnInputFlagBit btn);
bool input_is_key_pressed(BtnInputFlagBit btn);
bool input_is_key_up(BtnInputFlagBit btn);
bool input_is_key_released(BtnInputFlagBit btn);
bool input_is_key_held(BtnInputFlagBit btn);
float input_get_joy_axis_movement(JoyAxis axis);

// Internal use
void input_update(uint32_t raw_btns, uint16_t raw_adc_x, uint16_t raw_adc_y);

#endif /* KIBBLE_INPUT_H */
