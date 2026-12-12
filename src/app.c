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
#include "launcher.h"

#define FS_TEST 0

#if (FS_TEST == 1)
#include "sd_fs/sd_diskio_test_hw.c"
#endif // FS_TEST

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
    HAL_GPIO_WritePin(PWR_LED_GPIO_Port, PWR_LED_Pin, GPIO_PIN_SET);

#if (FS_TEST == 1)
    sd_diskio_hw_test();
#endif // FS_TEST

    FRESULT res = sd_init();
    if (res != FR_OK) {
        LOG("sd_init error: %i\r\n", res);
    }

    launcher_run();

    // NOTE(vasilis): unreachable
    vTaskDelete(NULL);
}

void app_main(void) {
    display_hw_init(); // display init sequence
    input_joystick_init();
    audio_init();
    display_init();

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
