/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

/*
 * Notes about asset pipeline plan (should also work for audio)
 * Build stage: compress with LZ4 (SD stores blobs in a project defined folder)
 * Load time: read compressed blob from SD -> LZ4 decompress into RAM buffer (probably in a Texture2D style struct) -> clean cache
 * Draw time: DMA2D blit into frame buffer -> MDMA sends to display
 */

#include "display.h"
#include "display_internal.h"
#include "display_commands.h"

#include <stdint.h>
#include <string.h>
#include <assert.h>

#include "FreeRTOS.h" // IWYU pragma: keep
#include "stm32h7a3xxq.h"
#include "task.h"

#include "main.h"
#include "stm32h7xx_hal.h"

#include "mdma.h"
#include "dma2d.h"

#include "mem_sections.h"
#include "stm32h7xx_hal_gpio.h"
#include "stm32h7xx_hal_tim.h"
#include "tim.h"

#include "log.h"

#define DISPLAY_BUS_WIDTH FMC_NORSRAM_MEM_BUS_WIDTH_8
#define DISPLAY_FMC_BASE 0x60000000u // NE1 bank base
#define DC_ADDR_LINE 16
#define DISPLAY_TIMEOUT_MS 100

#define DISPLAY_NOTIFY_MDMA 0
#define DISPLAY_NOTIFY_TE 1
#define DISPLAY_NOTIFY_DMA2D 2

#if (DISPLAY_BUS_WIDTH == FMC_NORSRAM_MEM_BUS_WIDTH_8)
// NOTE(vasilis): MMIO's for FMC peripheral: writing to them initiates tx
#define CMD_ADDR ((volatile uint8_t *)DISPLAY_FMC_BASE)
#define DATA_ADDR ((volatile uint8_t *)(DISPLAY_FMC_BASE + (1u << DC_ADDR_LINE)))
#elif (DISPLAY_BUS_WIDTH == FMC_NORSRAM_MEM_BUS_WIDTH_16)
#define CMD_ADDR ((volatile uint16_t *)DISPLAY_FMC_BASE)
#define DATA_ADDR ((volatile uint16_t *)(DISPLAY_FMC_BASE + (1u << (DC_ADDR_LINE + 1u))))
#else
#error "FMC bus width must be 8 or 16"
#endif

// private functions:
static inline void display_write_cmd(ST7789VI_Cmd cmd);
static inline void display_write_data(uint16_t data);
static inline void display_hw_reset(void);
static void mdma_tx_err_callback(MDMA_HandleTypeDef *hmdma);
static void mdma_tx_cplt_callback(MDMA_HandleTypeDef *hmdma);
static void display_dma2d_wait_idle(void);

// private variables
static DMA2D_HandleTypeDef *dma2d_handle = &hdma2d;
static TIM_HandleTypeDef *pwm_handle = &htim14;
static MDMA_HandleTypeDef *mdma_handle = &hmdma_mdma_channel0_sw_0; // mdma handle alias

static uint32_t ccr_max;
static volatile uint32_t mdma_busy = 0;
static volatile uint32_t mdma_error = HAL_MDMA_ERROR_NONE;
static volatile uint32_t dma2d_busy = 0;
static volatile uint32_t dma2d_error = HAL_DMA2D_ERROR_NONE;

// Frame buffer (tx buffer)
// NOTE(vasilis): pixel x,y is fb[x * SCREEN_WIDTH + y]
static DMA_NOCACHE uint16_t fb_0[FB_SIZE_16BIT];
static DMA_NOCACHE uint16_t fb_1[FB_SIZE_16BIT];
static uint16_t *fb_table[] = {fb_0, fb_1};
static uint32_t curr_fb_index = 0;
static TaskHandle_t caller;

// Sets pwm duty cycle
static inline void display_set_pwm_duty_cycle(uint32_t value) {
    __HAL_TIM_SET_COMPARE(pwm_handle, TIM_CHANNEL_1, value);
}

// Sets brightness. Clamps `brightness` to [0,1]
void display_set_brightness(float brightness) {
    uint32_t val;
    if (brightness > 1.0f) {
        brightness = 1.0f;
    }
    if (!(brightness > 0.0f)) {
        brightness = 0.0f;
    }
    val = (uint32_t)(ccr_max * brightness * brightness + 0.5f);
    display_set_pwm_duty_cycle(val);
}

typedef enum {
    DISPLAY_ERROR_NONE = 0u,
    DISPLAY_ERROR_MDMA = (1u << 1),
    DISPLAY_ERROR_DMA2D = (1u << 2),
} DISPLAY_ERROR_CODE;

// Swaps and returns fb pointer
uint16_t *display_ll_begin_frame(void) {
    if (caller == NULL) {
        caller = xTaskGetCurrentTaskHandle();
    }
    curr_fb_index = !curr_fb_index;
    return fb_table[curr_fb_index];
}

uint32_t display_ll_fb_index_from_xy(uint32_t x, uint32_t y) {
    assert(x < SCREEN_WIDTH);
    assert(y < SCREEN_HEIGHT);
    return x * SCREEN_HEIGHT + y;
}

static inline void display_dma2d_set_addresses(const void *src, Display_Clip_Rect rect, bool blend, bool is_a8) {
    uint32_t fb_index = display_ll_fb_index_from_xy(rect.dst_x, rect.dst_y);
    if (blend) DMA2D->BGMAR = (uint32_t)(fb_table[curr_fb_index] + fb_index);
    DMA2D->OMAR = (uint32_t)(fb_table[curr_fb_index] + fb_index);
    if (src != NULL) {
        if (is_a8) {
            DMA2D->FGMAR = (uint32_t)((const uint8_t *)src + rect.skip_left * rect.src_h + rect.skip_top);
        } else {
            DMA2D->FGMAR = (uint32_t)((const uint16_t *)src + rect.skip_left * rect.src_h + rect.skip_top);
        }
    }
}

static inline void display_dma2d_set_strides(Display_Clip_Rect rect, bool blend) {
    DMA2D->FGOR = rect.src_h - rect.visible_h;
    if (blend) DMA2D->BGOR = SCREEN_HEIGHT - rect.visible_h;
    DMA2D->OOR = SCREEN_HEIGHT - rect.visible_h;
    DMA2D->NLR = (rect.visible_h << DMA2D_NLR_PL_Pos) | rect.visible_w;
}

static inline void display_dma2d_init_transfer(uint32_t cr_mode) {
    __DSB();
    DMA2D->CR = cr_mode | DMA2D_CR_CEIE | DMA2D_CR_TCIE | DMA2D_CR_TEIE | DMA2D_CR_START;
}

static inline void display_dma2d_set_colour_mode(uint32_t colour_mode, bool blend) {
    DMA2D->FGPFCCR = colour_mode;
    if (blend) DMA2D->BGPFCCR = DMA2D_INPUT_RGB565;
}

static inline void display_dma2d_set_params_from_format(Display_Image_Format format, uint32_t *input_mode, uint32_t *cr_mode, bool *blend) {
    switch (format) {
    case DISPLAY_INPUT_ARGB4444:
        *input_mode = DMA2D_INPUT_ARGB4444;
        *cr_mode = DMA2D_M2M_BLEND;
        *blend = true;
        break;
    case DISPLAY_INPUT_RGB565:
        *input_mode = DMA2D_INPUT_RGB565;
        *cr_mode = DMA2D_M2M;
        *blend = false;
        break;
    case DISPLAY_INPUT_L8:
        *input_mode = DMA2D_INPUT_L8;
        *cr_mode = DMA2D_M2M_BLEND;
        *blend = true;
    }
}

#define ASSERT_RECT_NOT_OOB(rect)                                   \
    do {                                                            \
        assert((rect).visible_w > 0);                               \
        assert((rect).visible_h > 0);                               \
        assert((rect).dst_x + (rect).visible_w <= SCREEN_WIDTH);    \
        assert((rect).dst_y + (rect).visible_h <= SCREEN_HEIGHT);   \
        assert((rect).skip_top + (rect).visible_h <= (rect).src_h); \
    } while (0)

static inline uint32_t rgb565_to_rgb888(uint16_t colour) {
    uint32_t red = (colour >> 11) & 0x1f;
    uint32_t green = (colour >> 5) & 0x3f;
    uint32_t blue = colour & 0x1f;
    red = (red << 3) | (red >> 2);
    green = (green << 2) | (green >> 4);
    blue = (blue << 3) | (blue >> 2);
    return (red << 16) | (green << 8) | blue;
}

void display_dma2d_ll_set_clut(const uint32_t *clut, uint32_t size) {
    display_dma2d_wait_idle();
    dma2d_busy = 1;

    DMA2D->FGCMAR = (uint32_t)clut;
    DMA2D->FGPFCCR = (DMA2D_INPUT_ARGB8888 << DMA2D_FGPFCCR_CCM_Pos) | ((size - 1) << DMA2D_FGPFCCR_CS_Pos);

    __DSB();
    DMA2D->CR = DMA2D_CR_CTCIE | DMA2D_CR_CEIE | DMA2D_CR_TCIE | DMA2D_CR_TEIE | DMA2D_CR_CAEIE;
    DMA2D->FGPFCCR |= DMA2D_FGPFCCR_START;
}

void display_dma2d_ll_blend_a8(const uint8_t *src, Display_Clip_Rect clipped, uint16_t colour, uint8_t alpha) {
    ASSERT_RECT_NOT_OOB(clipped);

    // Claim bus
    display_dma2d_wait_idle();
    dma2d_busy = 1;

    uint32_t input_mode;
    uint32_t colour_mode;
    if (src != NULL) {
        input_mode = DMA2D_M2M_BLEND;
        colour_mode = (DMA2D_INPUT_A8) | (DMA2D_COMBINE_ALPHA << DMA2D_FGPFCCR_AM_Pos) | ((uint32_t)alpha << DMA2D_FGPFCCR_ALPHA_Pos);
    } else {
        input_mode = DMA2D_M2M_BLEND_FG;
        colour_mode = (DMA2D_INPUT_A8) | (DMA2D_REPLACE_ALPHA << DMA2D_FGPFCCR_AM_Pos) | ((uint32_t)alpha << DMA2D_FGPFCCR_ALPHA_Pos);
    }

    // Set colours
    DMA2D->FGCOLR = rgb565_to_rgb888(colour);
    display_dma2d_set_colour_mode(colour_mode, true);

    display_dma2d_set_addresses(src, clipped, true, true);

    display_dma2d_set_strides(clipped, true);

    display_dma2d_init_transfer(input_mode);
}

void display_dma2d_ll_blit(const void *src, Display_Clip_Rect clipped, Display_Image_Format format) {
    ASSERT_RECT_NOT_OOB(clipped);

    // Claim bus
    display_dma2d_wait_idle();
    dma2d_busy = 1;

    uint32_t input_mode;
    uint32_t cr_mode;
    bool blend;
    display_dma2d_set_params_from_format(format, &input_mode, &cr_mode, &blend);
    bool is_l8 = (input_mode == DMA2D_INPUT_L8);

    display_dma2d_set_colour_mode(input_mode, blend);

    display_dma2d_set_addresses(src, clipped, blend, is_l8);

    display_dma2d_set_strides(clipped, blend);

    display_dma2d_init_transfer(cr_mode);
}

void display_dma2d_ll_fill_rec(Display_Clip_Rect clipped, uint16_t colour) {
    ASSERT_RECT_NOT_OOB(clipped);

    display_dma2d_wait_idle();
    dma2d_busy = 1;

    DMA2D->OCOLR = colour;

    // Sets address to blit to
    uint32_t fb_index = display_ll_fb_index_from_xy(clipped.dst_x, clipped.dst_y);
    DMA2D->OMAR = (uint32_t)(fb_table[curr_fb_index] + fb_index);

    DMA2D->OOR = SCREEN_HEIGHT - clipped.visible_h;

    // Sets number of lines
    DMA2D->NLR = (clipped.visible_h << DMA2D_NLR_PL_Pos) | clipped.visible_w;

    display_dma2d_init_transfer(DMA2D_R2M);
}

static void display_dma2d_wait_idle(void) {
    while (dma2d_busy) {
        uint32_t status;
        if (xTaskNotifyWaitIndexed(DISPLAY_NOTIFY_DMA2D, 0, 0, &status, pdMS_TO_TICKS(DISPLAY_TIMEOUT_MS)) == pdFALSE) {
            LOG("dma2d timeout\r\n");
            Error_Handler();
        }
        if (status != DISPLAY_ERROR_NONE) {
            LOG("dma2d error: %lu\r\n", dma2d_error);
            Error_Handler();
        }
    }
}

// Wait for bus to be free and send the current frame buffer.
// This waits only if game was faster than the last transfer.
void display_ll_end_frame(void) {
    if (caller == NULL) {
        LOG("must call begin frame before end frame\r\n");
        return;
    }
    display_dma2d_wait_idle();

    while (mdma_busy) {
        uint32_t status;
        if (xTaskNotifyWaitIndexed(DISPLAY_NOTIFY_MDMA, 0, 0, &status, pdMS_TO_TICKS(DISPLAY_TIMEOUT_MS)) == pdFALSE) {
            LOG("mdma timeout\r\n");
            Error_Handler();
        }
        if (status != DISPLAY_ERROR_NONE) {
            LOG("mdma error: %lu\r\n", mdma_error);
            Error_Handler();
        }
    }

    xTaskNotifyStateClearIndexed(NULL, DISPLAY_NOTIFY_TE);
    if (xTaskNotifyWaitIndexed(DISPLAY_NOTIFY_TE, 0, 0, NULL, pdMS_TO_TICKS(50)) == pdFALSE) {
        LOG("TE timeout\r\n");
    }

    // Claim bus
    mdma_busy = 1;
    COMPILER_FENCE;

    // Init data cmd
    display_write_cmd(DCMD_RAMWR);
    __DSB(); // make sure DCMD_RAMWR is always before the mdma tx

    // Start tx with current fb
    if (HAL_MDMA_Start_IT(mdma_handle,
            (uint32_t)fb_table[curr_fb_index], // mdma source address
            (uint32_t)DATA_ADDR,               // mdma destination address
            SCREEN_WIDTH * 2,                  // mdma block length in bytes
            SCREEN_HEIGHT                      // mdma block count
            ) != HAL_OK) {
        Error_Handler();
    }
}

static inline void display_process_irq(uint32_t notify_index, DISPLAY_ERROR_CODE status) {
    if (caller == NULL) { // make sure everything else is set up before we consider display irq's
        return;
    }
    BaseType_t woken = pdFALSE;
    xTaskNotifyIndexedFromISR(caller, notify_index, status, eSetValueWithOverwrite, &woken);
    portYIELD_FROM_ISR(woken);
}

static void mdma_tx_cplt_callback(MDMA_HandleTypeDef *hmdma) {
    (void)hmdma;
    mdma_busy = 0;
    display_process_irq(DISPLAY_NOTIFY_MDMA, DISPLAY_ERROR_NONE);
}

static void mdma_tx_err_callback(MDMA_HandleTypeDef *hmdma) {
    mdma_error = HAL_MDMA_GetError(hmdma);
    display_process_irq(DISPLAY_NOTIFY_MDMA, DISPLAY_ERROR_MDMA);
}

void te_irq_callback(void) { // not static cause this must be seen by the GPIO irq dispatcher
    display_process_irq(DISPLAY_NOTIFY_TE, DISPLAY_ERROR_NONE);
}

static void dma2d_tx_cplt_callback(DMA2D_HandleTypeDef *hdma2d) {
    (void)hdma2d;
    dma2d_busy = 0;
    display_process_irq(DISPLAY_NOTIFY_DMA2D, DISPLAY_ERROR_NONE);
}

static void dma2d_tx_err_callback(DMA2D_HandleTypeDef *hdma2d) {
    dma2d_error = HAL_DMA2D_GetError(hdma2d);
    display_process_irq(DISPLAY_NOTIFY_DMA2D, DISPLAY_ERROR_DMA2D);
}

static void dma2d_clut_cplt_callback(DMA2D_HandleTypeDef *hdma2d) {
    (void)hdma2d;
    dma2d_busy = 0;
    display_process_irq(DISPLAY_NOTIFY_DMA2D, DISPLAY_ERROR_NONE);
}

void display_init(void) {

    // init buffers to 0 (RAM_NOCACHE is NOLOAD)
    memset(fb_0, 0, sizeof(fb_0));
    memset(fb_1, 0, sizeof(fb_1));

    // register mdma irq callbacks
    HAL_MDMA_RegisterCallback(mdma_handle, HAL_MDMA_XFER_CPLT_CB_ID, mdma_tx_cplt_callback);
    HAL_MDMA_RegisterCallback(mdma_handle, HAL_MDMA_XFER_ERROR_CB_ID, mdma_tx_err_callback);

    // register dma2d irq callbacks
    dma2d_handle->XferCpltCallback = dma2d_tx_cplt_callback;
    dma2d_handle->XferErrorCallback = dma2d_tx_err_callback;
    dma2d_handle->CLUTLoadingCpltCallback = dma2d_clut_cplt_callback;
}

//////////////////////
// HW INIT SEQUENCE //
//////////////////////

#define DISPLAY_MIN_RESET_DELAY_MS 120u
#define DCMD_COLMOD_RGB_LSB 4
#define DCMD_COLMOD_BITS_LSB 0
#define DCMD_COLMOD_BITS_16 (0x5 << DCMD_COLMOD_BITS_LSB)
#define DCMD_COLMOD_RGB_65K (0x5 << DCMD_COLMOD_RGB_LSB)

#define DCMD_MADCTL_MY_BITS (1u << 7)  // page address order
#define DCMD_MADCTL_MX_BITS (1u << 6)  // column address order
#define DCMD_MADCTL_MV_BITS (1u << 5)  // page/column order
#define DCMD_MADCTL_ML_BITS (1u << 4)  // line address order
#define DCMD_MADCTL_RGB_BITS (1u << 3) // rgb/bgr order
#define DCMD_MADCTL_MH_BITS (1u << 2)  // display data latch order

// runs  display init sequence
// NOTE(vasilis): this function blocks -- heavily (use at init, as the name suggests)
void display_hw_init(void) {
    // Hardware reset
    display_hw_reset();

    // Sleep out
    display_write_cmd(DCMD_SLPOUT);
    HAL_Delay(DISPLAY_MIN_RESET_DELAY_MS);

    // Display orientation -> transpose + flip (for landscape)
    display_write_cmd(DCMD_MADCTL);
    display_write_data(DCMD_MADCTL_MX_BITS);

    // Pixel format -> RGB565
    display_write_cmd(DCMD_COLMOD);
    display_write_data(DCMD_COLMOD_RGB_65K | DCMD_COLMOD_BITS_16);

    // Inversion on
    display_write_cmd(DCMD_INVON);

    // Tuning settings from manufacturer (https://support.newhavendisplay.com/hc/en-us/articles/4413934921879-2-4-TFT-ST7789-SPI-Controller):
    // Porch setting
    display_write_cmd(DCMD_PORCTRL);
    display_write_data(0x0c);
    display_write_data(0x0c);
    display_write_data(0x00);
    display_write_data(0x33);
    display_write_data(0x33);

    // Gate control
    display_write_cmd(DCMD_GCTRL);
    display_write_data(0x35);

    // VCOM setting
    display_write_cmd(DCMD_VCOMS);
    display_write_data(0x2b);

    // LCM control
    display_write_cmd(DCMD_LCMCTRL);
    display_write_data(0x2c);

    // VDV and VRH Command Enable
    display_write_cmd(DCMD_VDVVRHEN);
    display_write_data(0x01);
    display_write_data(0xff);

    // VRH set
    display_write_cmd(DCMD_VRHS);
    display_write_data(0x11);

    // VDV set
    display_write_cmd(DCMD_VDVS);
    display_write_data(0x20);

    // Frame Rate control in normal mode
    display_write_cmd(DCMD_FRCTRL2);
    display_write_data(0x0f); // 60Hz

    // Power Control 1
    display_write_cmd(DCMD_PWCTRL1);
    display_write_data(0xa4);
    display_write_data(0xa1);

    // Positive voltage gamma control
    display_write_cmd(DCMD_PVGAMCTRL);
    display_write_data(0xd0);
    display_write_data(0x00);
    display_write_data(0x05);
    display_write_data(0x0e);
    display_write_data(0x15);
    display_write_data(0x0d);
    display_write_data(0x37);
    display_write_data(0x43);
    display_write_data(0x47);
    display_write_data(0x09);
    display_write_data(0x15);
    display_write_data(0x12);
    display_write_data(0x16);
    display_write_data(0x19);

    // Negative voltage gamma control
    display_write_cmd(DCMD_NVGAMCTRL);
    display_write_data(0xd0);
    display_write_data(0x00);
    display_write_data(0x05);
    display_write_data(0x0d);
    display_write_data(0x0c);
    display_write_data(0x06);
    display_write_data(0x2d);
    display_write_data(0x44);
    display_write_data(0x40);
    display_write_data(0x0e);
    display_write_data(0x1c);
    display_write_data(0x18);
    display_write_data(0x16);
    display_write_data(0x19);
    // end of manufacturer tuning settings

    // Endianness fix (NOTE(vasilis): for Prototype only as final will use 16-bit direct)
    display_write_cmd(DCMD_RAMCTRL);
    display_write_data(0x00);
    display_write_data(0xf8); // only sets the relevant bit

    // X address start/end -> sets 0..319
    display_write_cmd(DCMD_CASET);
    display_write_data(0x00);
    display_write_data(0x00);
    display_write_data(0x01);
    display_write_data(SCREEN_HEIGHT - 1u);

    // Y address start/end -> sets 0..239
    display_write_cmd(DCMD_RASET);
    display_write_data(0x00);
    display_write_data(0x00);
    display_write_data(0x01);
    display_write_data(0x3f);

    // Display on
    display_write_cmd(DCMD_DISPON);

    // TE pin on
    display_write_cmd(DCMD_TEON);
    display_write_data(0x00); // V-Blanking only (one pulse per frame on end)

    // store ccr_max
    ccr_max = __HAL_TIM_GET_AUTORELOAD(pwm_handle) + 1u;
    HAL_Delay(10);

    HAL_TIM_PWM_Start(pwm_handle, TIM_CHANNEL_1);
    display_set_brightness(1.0f);
}

static inline void display_hw_reset(void) {
    HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(1); // make sure rst is not rejected
    HAL_GPIO_WritePin(LCD_RST_GPIO_Port, LCD_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(DISPLAY_MIN_RESET_DELAY_MS);
}

// 'manual' writing cmd/data needed for init sequence
// After that MDMA interface takes over
static inline void display_write_cmd(ST7789VI_Cmd cmd) {
    *CMD_ADDR = cmd;
}

// 'manual' writing cmd/data needed for init sequence
// After that MDMA interface takes over
static inline void display_write_data(uint16_t data) {
    *DATA_ADDR = data;
}
