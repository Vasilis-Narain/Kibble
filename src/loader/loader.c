/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "loader.h"

#include "kibble_api.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mem_sections.h"
#include "stm32h7a3xxq.h"

#include "ff.h"
#include "display.h"
#include "launcher.h"
#include "input.h"
#include "audio.h"

// Linker symbols
extern uint32_t _game_start[];
extern uint32_t _game_end[];
extern uint32_t _game_section_size[];

static AXI_BSS FIL scratch_fil;
bool loader_public_load_kbpal(const char *path, uint32_t *out) {
    FRESULT res = loader_load_kbpal(&scratch_fil, path, out);
    if (res != FR_OK) return false;
    return true;
}
bool loader_public_load_kbim(const char *path, uint8_t *out, Display_Image_t *img_desc) {
    FRESULT res = loader_load_kbim(&scratch_fil, path, out, img_desc);
    if (res != FR_OK) return false;
    return true;
}

static const KibbleApi api = {
    .version = 1,

    // Input
    .input_poll = input_poll,
    .is_key_pressed = input_is_key_pressed,
    .get_joy_axis_movement = input_get_joy_axis_movement,

    // Game ctrl
    .game_should_close = loader_game_should_close,
    .close_game = loader_close_game,

    // Drawing
    .begin_frame = display_begin_frame,
    .end_frame = display_end_frame,
    .clear_background = display_clear_background,
    .draw_rec = display_draw_rec,
    .draw_image = display_draw_image,
    .set_clut = display_dma2d_ll_set_clut,

    // Audio
    .sfx_load_from_raw_pcm = audio_sfx_load_from_raw_pcm,
    .play_sfx = audio_play_sfx,
    .audio_sfx_reset = audio_sfx_reset,
    .audio_play_sfx = audio_play_sfx,
    .audio_stop = audio_stop,
    .audio_resume = audio_resume,
    .audio_is_playing = audio_is_playing,
    .audio_set_master_volume = audio_set_master_volume,

    // Loading
    .load_kbim = loader_public_load_kbim,
    .load_kbpal = loader_public_load_kbpal,
};

static uint8_t *game_dst = (uint8_t *)_game_start;

#define PATH_BUFF_MAX_SIZE (FF_MAX_LFN * 2 + 3) // 3 chars: "//\0"
static char path[PATH_BUFF_MAX_SIZE];

static volatile bool game_closed = true;

void loader_close_game(void) {
    game_closed = true;
}

bool loader_game_should_close(void) {
    return game_closed;
}

static FIL fil;

FRESULT loader_call_game(const KibbleGame *game) {
    FRESULT res;

    int32_t n = snprintf(path, sizeof(path), "/%s/%s", game->name, game->bin_name);
    if (n < 0 || n >= (int32_t)sizeof(path)) {
        return FR_INVALID_NAME;
    }

    res = f_open(&fil, (const char *)path, FA_READ);
    if (res != FR_OK) return res;

    // NOTE(vasilis): Who said we can't have 0 initialised memory?
    memset(game_dst, 0, (uint32_t)_game_section_size);

    UINT bytes_read;
    res = f_read(&fil, game_dst, (uint32_t)_game_section_size, &bytes_read);
    if (res != FR_OK) return res;

    res = f_close(&fil);
    if (res != FR_OK) return res;

    const KibbleGameHeader *header = (const KibbleGameHeader *)game_dst;

    SCB_CleanDCache_by_Addr((uint32_t *)game_dst, bytes_read);

    // TODO(vasilis): check bss_end (from game) when we use it

    if (header->magic == KIBBLE_GAME_MAGIC && header->version == KIBBLE_API_VERSION) {

        game_closed = false;
        SCB_InvalidateICache();
        header->entry(&api);

        // NOTE(vasilis): not strictly necessary (helps me sleep at night)
        memset(game_dst, 0, (uint32_t)_game_section_size);

        return FR_OK;
    }

    // NOTE(vasilis): this means api version mismatch or bad magic
    return FR_INVALID_PARAMETER;
}

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t w;
    uint32_t h;
    Display_Image_Format format;
    uint32_t compression;
} Kibble_kbim_Header;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t size;
} Kibble_kbpal_Header;

#define LOADER_MAX_KBPAL_BUFF_SIZE 256
FRESULT loader_load_kbpal(FIL *fil, const char *path, uint32_t *out) {
    FRESULT res = f_open(fil, path, FA_READ);
    if (res != FR_OK) return res;

    UINT bytes_read;

    Kibble_kbpal_Header kbpal_header;
    res = f_read(fil, &kbpal_header, sizeof(kbpal_header), &bytes_read);
    if (res != FR_OK) return res;
    if (bytes_read != sizeof(kbpal_header)) return FR_INVALID_OBJECT;

    if (kbpal_header.size > 256 || kbpal_header.magic != KIBBLE_PALETTE_MAGIC || kbpal_header.version != KIBBLE_PALETTE_VERSION) return FR_INVALID_OBJECT;

    bytes_read = 0;

    res = f_read(fil, out, kbpal_header.size * 4, &bytes_read);
    if (bytes_read != kbpal_header.size * 4 || res != FR_OK) return res;

    res = f_close(fil);
    if (res != FR_OK) return res;

    SCB_CleanDCache_by_Addr(out, bytes_read);
    return res;
}

FRESULT loader_load_kbim(FIL *fil, const char *path, uint8_t *out, Display_Image_t *img_desc) {
    FRESULT res = f_open(fil, path, FA_READ);
    if (res != FR_OK) return res;

    UINT bytes_read;

    Kibble_kbim_Header kbim_header;
    res = f_read(fil, &kbim_header, sizeof(kbim_header), &bytes_read);
    if (bytes_read != sizeof(kbim_header) || res != FR_OK) return res;

    if (kbim_header.magic != KIBBLE_IMAGE_MAGIC || kbim_header.version != KIBBLE_IMAGE_VERSION) return FR_INVALID_OBJECT;
    if (kbim_header.w > ICON_MAX_W) return FR_INVALID_OBJECT;
    if (kbim_header.h > ICON_MAX_H) return FR_INVALID_OBJECT;
    if (kbim_header.format != DISPLAY_INPUT_L8) return res;

    bytes_read = 0;

    res = f_read(fil, out, kbim_header.w * kbim_header.h, &bytes_read);
    if (bytes_read != kbim_header.w * kbim_header.h || res != FR_OK) return res;
    img_desc->data = out;
    img_desc->width = kbim_header.w;
    img_desc->height = kbim_header.h;
    img_desc->format = kbim_header.format;

    res = f_close(fil);
    if (res != FR_OK) return res;

    SCB_CleanDCache_by_Addr(out, bytes_read);
    return res;
}
