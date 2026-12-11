/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "app.h"

// freertos
#include "FreeRTOS.h" // IWYU pragma: keep
#include "task.h"

// Fat fs
#include "main.h"
#include "input.h"
#include "audio.h"
#include "display.h"
#include "log.h"
#include "sd.h"
#include "FiraCodeNerdFont_Reg.h"
#include "test_icon.h"
#include "launcher.h"

#define FS_TEST 0

#if (FS_TEST == 1)
#include "sd_fs/sd_diskio_test_hw.c"
#endif // FS_TEST

// NOTE(vasilis): tmp for on-device testing of Sfx system
#include "laser_shoot.h"
static Sfx laser;

// freeRTOS hooks
void vApplicationMallocFailedHook(void) {
    configASSERT(0);
}
void vApplicationStackOverflowHook(TaskHandle_t t, char *n) {
    (void)t;
    (void)n;
    configASSERT(0);
}

// GPIO IRQ dispatcher
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    switch (GPIO_Pin) {
    case SD_DET_Pin:
        sd_det_irq_callback();
        break;
    case LCD_TE_Pin:
        te_irq_callback();
        break;
    default: // not implemented pins
        break;
    }
}

extern Games games;

static void frame_loop(void *pvParameters) {
    (void)pvParameters;

#if (FS_TEST == 1)
    sd_diskio_hw_test();
#endif // FS_TEST

    static uint32_t frame = 0;
    int32_t selection_x = 0;
    int32_t selection_y = 0;
    uint32_t games_counter = 0;
    bool can_move = true;
    Display_Image_t test_image = (Display_Image_t){
        .data = test_icon,
        .height = 16,
        .width = 16,
        .format = DISPLAY_INPUT_RGB565,
    };
    FRESULT res = sd_init();
    if (res != FR_OK) {
        LOG("sd_init error: %i\r\n", res);
    }
    launcher_init();
    launcher_print_games();
    for (;;) {
        input_poll();

        if (input_is_key_pressed(INPUT_A)) {
            log_printf("Input A is pressed\r\n");

            // NOTE(vasilis): tmp for on-device testing of Sfx system
            audio_play_sfx(laser);
        }
        if (input_is_key_pressed(INPUT_JOY_SEL)) {
            log_printf("Input JOY_SEL is pressed\r\n");

            // NOTE(vasilis): tmp for on-device testing of Sfx system
            audio_play_sfx(laser);
        }

        int32_t x = (int32_t)(input_get_joy_axis_movement(AXIS_X) * 100);
        int32_t y = (int32_t)(input_get_joy_axis_movement(AXIS_Y) * 100);

        int32_t nlines = (games.size + 3) / 3;
        if (x == 0 && y == 0) can_move = true;
        if (can_move) {
            if (x < -5) {
                can_move = false;
                selection_x = (selection_x == 0) ? 0 : selection_x - 1;
            } else if (x > 5) {
                can_move = false;
                selection_x = (selection_x == 2) ? 2 : selection_x + 1;
            }
            if (y > 5) {
                can_move = false;
                selection_y = (selection_y == 0) ? 0 : selection_y - 1;
            } else if (y < -5) {
                can_move = false;
                selection_y = (selection_y == (nlines - 1)) ? nlines - 1 : selection_y + 1;
            }
        }
        if (selection_y == (nlines - 1)) {
            if (selection_x >= (int32_t)(games.size % 3) - 1) selection_x = (games.size % 3) - 1;
        }
        if (++frame % 20 == 0) {
            HAL_GPIO_TogglePin(PWR_LED_GPIO_Port, PWR_LED_Pin);
            log_printf("x: %i, y: %i\r\n", selection_x, selection_y);
        }

        display_begin_frame();

        display_clear_background(0xFFFF);

        // NOTE(vasilis): launcher

        Display_Text_Size text_size;
        int32_t menu_bar_y = 16;
        int32_t main_section_x_pad = 16;
        int32_t intra_element_pad = 8;
        int32_t intra_row_pad = 16;
        int32_t element_size = 92;
        int32_t main_section_y_pad = intra_element_pad + menu_bar_y;

        int32_t selected_x = main_section_x_pad + (selection_x * (element_size + intra_element_pad));
        int32_t selected_y = main_section_y_pad + ((selection_y > 1 ? 1 : selection_y) * (element_size + intra_row_pad));
        games_counter = (selection_y > 1) ? (3 * (selection_y - 1)) : 0;

        display_draw_rec(0, menu_bar_y, SCREEN_WIDTH, 5, 0x0u, 140); // menu bar separator
        display_draw_rec(selected_x, selected_y, element_size, element_size, 0x0u, 20);

        for (int i = 0; i < nlines; ++i) {
            for (int j = 0; j < 3; ++j) {
                if (games_counter >= games.size) goto done_drawing_games;

                int32_t elem_x = main_section_x_pad + (j * (element_size + intra_element_pad));
                int32_t elem_y = main_section_y_pad + (i * (element_size + intra_row_pad));

                int32_t icon_x = elem_x + (element_size - test_image.width) / 2;
                int32_t icon_y = elem_y + (element_size - test_image.height) / 2;

                display_draw_image(icon_x, icon_y, test_image);

                text_size = display_measure_text(games.games[games_counter].name, &FiraCodeNerdFont_Reg);

                display_draw_text(elem_x + ((element_size - text_size.width) / 2),
                    elem_y + element_size + 2,
                    games.games[games_counter].name, &FiraCodeNerdFont_Reg, 0x0u, 255);

                games_counter++;
            }
        }

    done_drawing_games:

        display_end_frame();
    }

    vTaskDelete(NULL);
}

void app_main(void) {
    display_hw_init(); // display init sequence
    input_joystick_init();
    audio_init();
    display_init();

    // NOTE(vasilis): tmp for on-device testing of Sfx system
    laser = audio_sfx_load(laser_shoot, LASER_SHOOT_LEN, 1.0f, LASER_SHOOT_RATE, SFX_PCM16, 4);

    if (log_init() == false) {
        Error_Handler();
    }

    if (xTaskCreate(frame_loop, "frame_loop", 512, NULL, 2, NULL) != pdPASS) {
        // NOTE(vasilis): fail here means insufficient heap memory for task
        Error_Handler();
    }
    vTaskStartScheduler();

    for (;;) {}
}
