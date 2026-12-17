/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "launcher.h"
#include "loader.h"

#include <stdint.h>
#include <string.h>
#include <stdio.h>

#include "ff.h"
#include "log.h"
#include "input.h"
#include "display.h"
#include "audio.h"
#include "FiraCodeNerdFont_Reg.h"
#include "stm32h7a3xxq.h"

// TODO(vasilis): temp
#include "test_icon.h"
#include "laser_shoot.h"
#include "mem_sections.h"
static Sfx laser;

static const Display_Image_t default_image = (Display_Image_t){
    .data = test_icon,
    .height = 16,
    .width = 16,
    .format = DISPLAY_INPUT_RGB565,
};

#define PATH_BUFF_MAX_SIZE (FF_MAX_LFN * 2 + 3) // 3 chars: "//\0"
static AXI_BSS KibbleGames root;
static bool launcher_initialised;
static char scratch_path[PATH_BUFF_MAX_SIZE];

#define LAUNCHER_MENU_BAR_Y 16
#define LAUNCHER_MAIN_SECTION_X_PAD 16
#define LAUNCHER_INTRA_ELEMENT_PAD 8
#define LAUNCHER_INTRA_ROW_PAD 16
#define LAUNCHER_ELEMENT_SIZE 92
#define LAUNCHER_MAIN_SECTION_Y_PAD (LAUNCHER_INTRA_ELEMENT_PAD + LAUNCHER_MENU_BAR_Y)

static void launcher_print_games(void);
static FRESULT launcher_index_games(const char *path);
static void launcher_init(void);
static void launcher_render_games(uint32_t *games_counter, uint32_t selection_x, uint32_t selection_y);
static void launcher_set_selection(int32_t *selection_x, int32_t *selection_y, bool *can_move, int32_t nlines);

void launcher_run(void) {
    launcher_init();
    launcher_print_games();

    int32_t selection_x = 0;
    int32_t selection_y = 0;
    uint32_t games_counter = 0;
    bool can_move = true;

    // NOTE(vasilis): Test data
    laser = audio_sfx_load_from_raw_pcm(laser_shoot, LASER_SHOOT_LEN, 1.0f, LASER_SHOOT_RATE, SFX_PCM16, 4);

    for (;;) {
        input_poll();

        int32_t nlines = (root.size + 2) / 3;

        if (root.size > 0) {
            launcher_set_selection(&selection_x, &selection_y, &can_move, nlines);

            if (input_is_key_pressed(INPUT_A)) {

                FRESULT res = loader_call_game(&root.games[selection_x + 3 * selection_y]);
                if (res != FR_OK) {
                    LOG("loader_call_game bad return: %i\r\n", res);
                }
            }
        }

        display_begin_frame();

        display_clear_background(0xFFFF);

        launcher_render_games(&games_counter, selection_x, selection_y);

        display_end_frame();
    }
}

static void launcher_set_selection(int32_t *selection_x, int32_t *selection_y, bool *can_move, int32_t nlines) {

    int32_t curr_x = *selection_x;
    int32_t curr_y = *selection_y;
    int32_t x = (int32_t)(input_get_joy_axis_movement(AXIS_X) * 100);
    int32_t y = (int32_t)(input_get_joy_axis_movement(AXIS_Y) * 100);

    if (x == 0 && y == 0) *can_move = true;
    if (*can_move) {
        if (x < -5 || input_is_key_pressed(INPUT_LEFT)) {
            *can_move = false;
            *selection_x = (curr_x == 0) ? 0 : curr_x - 1;
        } else if (x > 5 || input_is_key_pressed(INPUT_RIGHT)) {
            *can_move = false;
            *selection_x = (curr_x == 2) ? 2 : curr_x + 1;
        }
        if (y > 5 || input_is_key_pressed(INPUT_DOWN)) {
            *can_move = false;
            *selection_y = (curr_y == 0) ? 0 : curr_y - 1;
        } else if (y < -5 || input_is_key_pressed(INPUT_UP)) {
            *can_move = false;
            *selection_y = (curr_y == (nlines - 1)) ? nlines - 1 : curr_y + 1;
        }
    }
    if (*selection_y == (nlines - 1)) {
        int32_t last_x = (int32_t)((root.size - 1) % 3);

        if (*selection_x > last_x) *selection_x = last_x;
    }
}

static void launcher_render_games(uint32_t *games_counter, uint32_t selection_x, uint32_t selection_y) {
    if (root.size == 0) return;

    Display_Text_Size text_size;
    int32_t nlines = (root.size + 2) / 3;

    int32_t selected_x = LAUNCHER_MAIN_SECTION_X_PAD + (selection_x * (LAUNCHER_ELEMENT_SIZE + LAUNCHER_INTRA_ELEMENT_PAD));
    int32_t selected_y = LAUNCHER_MAIN_SECTION_Y_PAD + ((selection_y > 1 ? 1 : selection_y) * (LAUNCHER_ELEMENT_SIZE + LAUNCHER_INTRA_ROW_PAD));
    *games_counter = (selection_y > 1) ? (3 * (selection_y - 1)) : 0;

    display_draw_rec(0, LAUNCHER_MENU_BAR_Y, SCREEN_WIDTH, 5, 0x0u, 140); // menu bar separator
    display_draw_rec(selected_x, selected_y, LAUNCHER_ELEMENT_SIZE, LAUNCHER_ELEMENT_SIZE, 0x0u, 15);

    for (int i = 0; i < nlines; ++i) {
        for (int j = 0; j < 3; ++j) {
            if (*games_counter >= root.size) return;
            KibbleGame *game = &root.games[*games_counter];

            const Display_Image_t *icon;
            if (game->has_icon) {
                icon = &game->icon;
                display_dma2d_ll_set_clut(game->icon_clut, sizeof(game->icon_clut) / sizeof(*game->icon_clut));
            } else {
                icon = &default_image;
            }

            int32_t elem_x = LAUNCHER_MAIN_SECTION_X_PAD + (j * (LAUNCHER_ELEMENT_SIZE + LAUNCHER_INTRA_ELEMENT_PAD));
            int32_t elem_y = LAUNCHER_MAIN_SECTION_Y_PAD + (i * (LAUNCHER_ELEMENT_SIZE + LAUNCHER_INTRA_ROW_PAD));

            int32_t icon_x = elem_x + (LAUNCHER_ELEMENT_SIZE - icon->width) / 2;
            int32_t icon_y = elem_y + (LAUNCHER_ELEMENT_SIZE - icon->height) / 2;

            display_draw_image(icon_x, icon_y, *icon);

            text_size = display_measure_text(game->name, &FiraCodeNerdFont_Reg);

            display_draw_text(elem_x + ((LAUNCHER_ELEMENT_SIZE - text_size.width) / 2),
                elem_y + LAUNCHER_ELEMENT_SIZE + 2,
                game->name, &FiraCodeNerdFont_Reg, 0x0u, 150);

            (*games_counter)++;
        }
    }
}

static void launcher_init(void) {
    if (!launcher_initialised) {
        memset(&root, 0, sizeof(root));
        launcher_index_games("/");
        launcher_initialised = true;
    }
}

static char path_buff[FF_MAX_LFN + 2];

#define KIBBLE_IMAGE_MAGIC 0x4d49424b
#define KIBBLE_PALETTE_MAGIC 0x4c50424b
#define KIBBLE_IMAGE_VERSION 1
#define KIBBLE_PALETTE_VERSION 1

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

static DIR dir;
static FILINFO fno;
static DIR game_dir;
static FILINFO game_fno;
static FIL scratch_fil;

static FRESULT launcher_index_games(const char *path) {
    FRESULT res;
    int32_t nfile;
    int32_t ndir;

    res = f_opendir(&dir, path);

    if (res == FR_OK) { // open dir
        nfile = 0;
        ndir = 0;
        for (;;) {
            if (ndir >= MAX_GAMES) break;

            res = f_readdir(&dir, &fno); // read dir item
            if (res != FR_OK) break;

            if (fno.fname[0] == 0) break; // error or end

            if (fno.fname[0] == '.') continue; // hidden . files
            if (fno.fattrib & (AM_SYS | AM_HID)) continue;

            if (fno.fattrib & AM_DIR) { // is game dir

                // build path
                sprintf(path_buff, "/%s", fno.fname);

                // open game dir
                res = f_opendir(&game_dir, path_buff);
                bool bin_found = false;
                bool icon_clut_found = false;
                bool icon_data_found = false;
                bool game_found = false;
                if (res == FR_OK) {
                    for (;;) {
                        res = f_readdir(&game_dir, &game_fno);
                        if (res != FR_OK) break;
                        if (game_fno.fname[0] == 0) break;      // error or end
                        if (game_fno.fname[0] == '.') continue; // hidden . files
                        if (game_fno.fattrib & (AM_SYS | AM_HID)) continue;

                        if (!(game_fno.fattrib & AM_DIR)) {
                            int32_t len = strlen(game_fno.fname);
                            if (!game_found) {
                                // register game name
                                game_found = true;
                                strncpy((char *)root.games[ndir].name, fno.fname, FF_MAX_LFN);
                                root.games[ndir].name[FF_MAX_LFN - 1] = '\0';
                                ndir++;
                            }
                            KibbleGame *game = &root.games[ndir - 1];

                            if (!(len < 5) && !bin_found && strcmp(&game_fno.fname[len - 4], ".bin") == 0) {
                                // register binary name
                                bin_found = true;
                                strncpy((char *)game->bin_name, game_fno.fname, FF_MAX_LFN);
                                game->bin_name[FF_MAX_LFN - 1] = '\0';
                            }

                            if (!(len < 6) && !icon_clut_found && strcmp(&game_fno.fname[len - 6], ".kbpal") == 0) {
                                // TODO(vasilis): errors

                                int32_t n = snprintf(scratch_path, sizeof(scratch_path), "/%s/%s", game->name, game_fno.fname);
                                if (n < 0 || n >= (int32_t)sizeof(scratch_path)) {
                                    break;
                                }

                                res = f_open(&scratch_fil, (const char *)scratch_path, FA_READ);
                                if (res != FR_OK) break;
                                UINT bytes_read;

                                Kibble_kbpal_Header kbpal_header;
                                res = f_read(&scratch_fil, &kbpal_header, sizeof(kbpal_header), &bytes_read);
                                if (bytes_read != sizeof(kbpal_header) || res != FR_OK) break;

                                if (kbpal_header.size > 256 || kbpal_header.magic != KIBBLE_PALETTE_MAGIC || kbpal_header.version != KIBBLE_PALETTE_VERSION) break;

                                bytes_read = 0;

                                res = f_read(&scratch_fil, game->icon_clut, kbpal_header.size * 4, &bytes_read);
                                if (bytes_read != kbpal_header.size * 4 || res != FR_OK) break;

                                res = f_close(&scratch_fil);
                                if (res != FR_OK) break;

                                SCB_CleanDCache_by_Addr(game->icon_clut, bytes_read);

                                icon_clut_found = true;
                            }

                            if (!(len < 5) && !icon_data_found && strcmp(&game_fno.fname[len - 5], ".kbim") == 0) {
                                // TODO(vasilis): errors

                                int32_t n = snprintf(scratch_path, sizeof(scratch_path), "/%s/%s", game->name, game_fno.fname);
                                if (n < 0 || n >= (int32_t)sizeof(scratch_path)) {
                                    break;
                                }

                                res = f_open(&scratch_fil, (const char *)scratch_path, FA_READ);
                                if (res != FR_OK) break;
                                UINT bytes_read;

                                Kibble_kbim_Header kbim_header;
                                res = f_read(&scratch_fil, &kbim_header, sizeof(kbim_header), &bytes_read);
                                if (bytes_read != sizeof(kbim_header) || res != FR_OK) break;

                                if (kbim_header.magic != KIBBLE_IMAGE_MAGIC || kbim_header.version != KIBBLE_IMAGE_VERSION) break;
                                if (kbim_header.w > ICON_MAX_W) break;
                                if (kbim_header.h > ICON_MAX_H) break;

                                bytes_read = 0;

                                res = f_read(&scratch_fil, game->icon_pixels, kbim_header.w * kbim_header.h, &bytes_read);
                                if (bytes_read != kbim_header.w * kbim_header.h || res != FR_OK) break;
                                game->icon.data = game->icon_pixels;
                                game->icon.width = kbim_header.w;
                                game->icon.height = kbim_header.h;
                                if (kbim_header.format != DISPLAY_INPUT_L8) break;
                                game->icon.format = kbim_header.format;

                                res = f_close(&scratch_fil);
                                if (res != FR_OK) break;

                                SCB_CleanDCache_by_Addr(game->icon_pixels, bytes_read);

                                icon_data_found = true;
                            }

                            if (icon_clut_found && icon_data_found) {
                                game->has_icon = true;
                            }

                            if (game_found && bin_found && icon_clut_found && icon_data_found) {
                                break;
                            }
                        }
                    }
                    f_closedir(&game_dir);
                }

            } else { // is a file
                log_printf("%10u %s\r\n", fno.fsize, fno.fname);
                nfile++;
            }
        }
        f_closedir(&dir);
        LOG("%d valid game dirs, %d files.\r\n", ndir, nfile);
        root.size = ndir;
        root.initialized = true;
    } else {
        LOG("Failed to open \"%s\". (%u)\n", path, res);
    }

    return res;
}

static void launcher_print_games(void) {
    if (!root.initialized) return;

    for (uint32_t i = 0; i < root.size; ++i) {
        log_printf("Game [%u]: %s\r\n", i, root.games[i].name);
    }
}
