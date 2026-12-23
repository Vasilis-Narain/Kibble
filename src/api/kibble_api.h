/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_API_H
#define KIBBLE_API_H

#include <stdint.h>
#include <stdbool.h>
#include <assert.h>

#define KIBBLE_GAME_MAGIC 0x4D47424Bu // NOTE(vasilis): "KBGM" in memory
#define KIBBLE_API_VERSION 1u

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 240

#define KIBBLE_IMAGE_MAGIC 0x4d49424b   // KBIM
#define KIBBLE_PALETTE_MAGIC 0x4c50424b // KBPL
#define KIBBLE_IMAGE_VERSION 1
#define KIBBLE_PALETTE_VERSION 1

typedef uint16_t Sfx;
typedef uint16_t VoiceHandle;

enum {
    SFX_PCM8 = 0,
    SFX_PCM16,
    SFX_ADPCM,
};

typedef enum {
    DISPLAY_INPUT_ARGB4444,
    DISPLAY_INPUT_RGB565,
    DISPLAY_INPUT_L8,
} Display_Image_Format;

// TODO(vasilis): lifetime??
typedef struct {
    const void *data; // NOTE(vasilis): Loader should ensure data len = width x height
    uint16_t width;
    uint16_t height;
    Display_Image_Format format;
} Display_Image_t;

typedef struct {
    int32_t width;
    int32_t height;
} Display_Text_Size;

typedef enum {
    INPUT_A = 0,
    INPUT_X,
    INPUT_Y,
    INPUT_B,

    // dpad
    INPUT_DOWN,
    INPUT_LEFT,
    INPUT_UP,
    INPUT_RIGHT,

    // bumpers
    INPUT_LB,
    INPUT_RB,

    // start/select
    INPUT_START,
    INPUT_SELECT,

    // joystick select (joystick press)
    INPUT_JOY_SEL,

    // power
    INPUT_POWER,

    // number of inputs
    INPUT_NUMBER,
} BtnInputFlagBit;

typedef enum {
    AXIS_X = 0,
    AXIS_Y,
    AXIS_NUMBER,
} JoyAxis;

typedef struct {
    uint32_t curr;
    uint32_t last;

    // x, y take values between -1 and 1
    float joy_x;
    float joy_y;
} InputState;

#define BTN_INPUT_MASK(bit_pos) (1u << (bit_pos))

static_assert(INPUT_NUMBER == 14, "InputFlagBit enum must have 14 inputs!");

typedef struct {
    // function pointers
    uint32_t version;

    // input
    void (*input_poll)(void);
    bool (*is_key_pressed)(BtnInputFlagBit btn);
    float (*get_joy_axis_movement)(JoyAxis axis);

    // game control
    bool (*game_should_close)(void);
    void (*close_game)(void);

    // drawing
    void (*begin_frame)(void);
    void (*end_frame)(void);
    void (*clear_background)(uint16_t colour);
    void (*draw_rec)(int32_t x, int32_t y, uint32_t w, uint32_t h, uint16_t colour, uint8_t alpha);
    void (*draw_image)(int32_t x, int32_t y, Display_Image_t image);
    // NOTE(vasilis)tmp?
    void (*set_clut)(const uint32_t *clut, uint32_t size);

    // audio
    Sfx (*sfx_load_from_raw_pcm)(const void *pcm, uint32_t len, float volume, uint16_t sample_rate, uint8_t format, uint8_t max_instances);
    VoiceHandle (*play_sfx)(Sfx sfx);
    void (*audio_sfx_reset)(void);
    VoiceHandle (*audio_play_sfx)(Sfx sfx);
    void (*audio_stop)(VoiceHandle voice);
    void (*audio_pause)(VoiceHandle voice);
    void (*audio_resume)(VoiceHandle voice);
    bool (*audio_is_playing)(VoiceHandle voice);
    void (*audio_set_master_volume)(float volume);

    // loading
    bool (*load_kbpal)(const char *path, uint32_t *out);
    bool (*load_kbim)(const char *path, uint8_t *out, Display_Image_t *img_desc);

} KibbleApi;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t size; // in uint8_t's
    uint32_t bss_size;
    void (*entry)(const KibbleApi *api);
} KibbleGameHeader;

#endif // KIBBLE_API_H
