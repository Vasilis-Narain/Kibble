/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "app.h"

// freertos
#include "FreeRTOS.h" // IWYU pragma: keep
#include "display.h"
#include "task.h"

// Fat fs
#include "main.h"
#include "input.h"
#include "audio.h"
#include "log.h"
#include "sd_internal.h"
#include "display_internal.h"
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
    uint32_t x_text = 10;
    uint32_t y_text = 20;
    uint32_t x_icon_diff = 124; // text + 124
    Display_Image_t test_image = (Display_Image_t){
        .data = test_icon,
        .height = 16,
        .width = 16,
        .format = DISPLAY_INPUT_RGB565,
    };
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
        if (x > 5) {
            x_text++;
        } else if (x < -5) {
            x_text = (x_text == 0) ? 0 : x_text - 1;
        }
        if (y > 5) {
            y_text = (y_text == 0) ? 0 : y_text - 1;
        } else if (y < -5) {
            y_text++;
        }

        if (++frame % 30 == 0) {
            HAL_GPIO_TogglePin(PWR_LED_GPIO_Port, PWR_LED_Pin);
            log_printf("%ld %ld\r\n", (long)x, (long)y);
        }

        display_begin_frame();
        // Some text
        // fill_buffer(++data);
        display_clear_background(0xFFFF);
        Display_Text_Size text_size = display_measure_text(games.games[0].name, &FiraCodeNerdFont_Reg);
        display_draw_text(x_text, y_text, games.games[0].name, &FiraCodeNerdFont_Reg, 0x0u);
        display_draw_image(x_text + text_size.width + 10, y_text, test_image);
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
