/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "sd.h"
#include "mem_sections.h"
#include "notify_idx.h"

#include "FreeRTOS.h" // IWYU pragma: keep
#include "portmacro.h"
#include "queue.h"
#include "task.h"

#include "ff.h"

DMA_NOCACHE FATFS sd_fs;

typedef struct {
    SD_Request_Op op;
    union {
        struct {
            SD_Fil_Handle handle;
            const char *path;
            SD_Open_Mode mode;
        } open;
        struct {
            SD_Fil_Handle handle;
            void *dst;
            uint32_t size;
        } read;
        struct {
            SD_Fil_Handle handle;
            uint32_t offset; // from 0
        } seek;
        struct {
            SD_Fil_Handle handle;
        } close;
        struct {
            SD_Dir_Handle handle;
            const char *path;
        } opendir;
        struct {
            SD_Dir_Handle handle;
            FILINFO *fno;
        } readdir;
        struct {
            SD_Dir_Handle handle;
        } closedir;
    } args;
    uint32_t bytes_read;
    TaskHandle_t caller;
} SD_Request;

// static FIL sd_music;
// TODO(vasilis): think about where these should be (DMANOCACHE, AXI)
#define SD_FIL_POOL_MAX_ENTRIES 10
static AXI_BSS __attribute__((aligned(32)))
FIL sd_fil_pool[SD_FIL_POOL_MAX_ENTRIES];
static uint32_t sd_fil_pool_count = 0;
static uint32_t sd_fil_pool_size = SD_FIL_POOL_MAX_ENTRIES;

#define SD_DIR_POOL_MAX_ENTRIES 10
static AXI_BSS __attribute__((aligned(32)))
DIR sd_dir_pool[SD_DIR_POOL_MAX_ENTRIES];
static uint32_t sd_dir_pool_count = 0;
static uint32_t sd_dir_pool_size = SD_FIL_POOL_MAX_ENTRIES;

static inline uint8_t sd_handle_get_index(SD_Fil_Handle handle) {
    return (uint8_t)(handle & 0xFFu);
}

static inline uint8_t sd_dir_handle_get_index(SD_Dir_Handle handle) {
    return (uint8_t)(handle & 0xFFu);
}

static inline uint8_t sd_handle_get_counter(SD_Fil_Handle handle) {
    return (uint8_t)(handle >> 8u);
}

// TODO(vasilis): gen counter stuff
static SD_Fil_Handle sd_fil_pool_alloc(void) {
    SD_Fil_Handle result;
    if (sd_fil_pool_count < sd_fil_pool_size) {
        uint8_t index = sd_fil_pool_count++;
        uint8_t gen_counter = 0;
        result = (gen_counter << 8) | index;
    } else {
        result = SD_HANDLE_ERROR;
    }
    return result;
}

// TODO(vasilis): gen counter stuff
static SD_Dir_Handle sd_dir_pool_alloc(void) {
    SD_Dir_Handle result;
    if (sd_dir_pool_count < sd_dir_pool_size) {
        uint8_t index = sd_dir_pool_count++;
        uint8_t gen_counter = 0;
        result = (gen_counter << 8) | index;
    } else {
        result = SD_HANDLE_ERROR;
    }
    return result;
}

static QueueHandle_t sd_music_q;
static QueueHandle_t sd_q;

static TaskHandle_t sd_task_handle;

static void sd_serve_music(SD_Request *request);
static void sd_serve_generic(SD_Request *request);

static void sd_task(void *params) {
    (void)params;
    f_mount(&sd_fs, "", 1);
    SD_Request *request;

    for (;;) {
        // long wait
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            // music wait (0 timeout)
            if (xQueueReceive(sd_music_q, &request, 0) == pdPASS) {
                // serve music
                sd_serve_music(request);
            } else if (xQueueReceive(sd_q, &request, 0) == pdPASS) {
                // serve other
                sd_serve_generic(request);
            } else {
                break;
            }
        }
    }
}

#define SD_PUSH_REQUEST(queue, request, status)                            \
    do {                                                                   \
        (request).caller = xTaskGetCurrentTaskHandle();                    \
        SD_Request *const ptr = &(request);                                \
        xTaskNotifyStateClearIndexed(NULL, NOTIFY_SD);                     \
        (void)xQueueSend((queue), &ptr, 0);                                \
        xTaskNotifyGive(sd_task_handle);                                   \
        xTaskNotifyWaitIndexed(NOTIFY_SD, 0, 0, &(status), portMAX_DELAY); \
    } while (0)

FRESULT sd_opendir(SD_Dir_Handle *handle, const char *path) {
    *handle = sd_dir_pool_alloc();

    if (*handle == SD_HANDLE_ERROR) return FR_TOO_MANY_OPEN_FILES;

    SD_Request request = {
        .op = SD_REQUEST_OPENDIR,
        .args.opendir = {
            .handle = *handle,
            .path = path,
        },
    };
    uint32_t res;
    SD_PUSH_REQUEST(sd_q, request, res);

    return res;
}

FRESULT sd_readdir(SD_Dir_Handle handle, FILINFO *fno) {

    if (handle == SD_HANDLE_ERROR) return FR_INVALID_PARAMETER;

    SD_Request request = {
        .op = SD_REQUEST_READDIR,
        .args.readdir = {
            .handle = handle,
            .fno = fno,
        },
    };
    uint32_t res;
    SD_PUSH_REQUEST(sd_q, request, res);

    return res;
}

FRESULT sd_open(SD_Fil_Handle *handle, const char *path, SD_Open_Mode mode) {
    *handle = sd_fil_pool_alloc();

    if (*handle == SD_HANDLE_ERROR) return FR_TOO_MANY_OPEN_FILES;

    SD_Request request = {
        .op = SD_REQUEST_OPEN,
        .args.open = {
            .handle = *handle,
            .path = path,
            .mode = mode,
        },
    };
    uint32_t res;
    SD_PUSH_REQUEST(sd_q, request, res);

    return res;
}

FRESULT sd_seek(SD_Fil_Handle handle, uint32_t offset) {
    if (handle == SD_HANDLE_ERROR) return FR_INVALID_PARAMETER;

    SD_Request request = {
        .op = SD_REQUEST_SEEK,
        .args.seek = {
            .handle = handle,
            .offset = offset,
        },
    };
    uint32_t res;
    SD_PUSH_REQUEST(sd_q, request, res);

    return res;
}

#define SD_CHUNK_SIZE 512

FRESULT sd_read_blocking(SD_Fil_Handle handle, void *dst, uint32_t size) {
    uint32_t bytes_left = size;
    uint8_t *out = (uint8_t *)dst;
    while (bytes_left > 0) {
        uint32_t bytes_to_read = (bytes_left > SD_CHUNK_SIZE) ? SD_CHUNK_SIZE : bytes_left;
        SD_Request request = {
            .op = SD_REQUEST_READ,
            .args.read = {
                .handle = handle,
                .dst = out,
                .size = bytes_to_read,
            },
        };
        uint32_t res;
        SD_PUSH_REQUEST(sd_q, request, res);

        if (res != FR_OK) {
            return res;
        }

        bytes_left -= bytes_to_read;
        out += bytes_to_read;
    }
    return FR_OK;
}

// NOTE(vasilis): Utility for open->read->close into dst
FRESULT sd_load(const char *path, uint32_t src_offset, void *dst, uint32_t size) {
    SD_Fil_Handle handle;

    FRESULT res = sd_open(&handle, path, SD_OPEN_READ);
    if (res != FR_OK) goto bad_close;

    res = sd_seek(handle, src_offset);
    if (res != FR_OK) goto bad_close;

    res = sd_read_blocking(handle, dst, size);
    if (res != FR_OK) goto bad_close;

    res = sd_close(handle);
    return res;

bad_close:
    sd_close(handle);
    return res;
}

FRESULT sd_close(SD_Fil_Handle handle) {
    SD_Request request = {
        .op = SD_REQUEST_CLOSE,
        .args.close = {
            .handle = handle,
        },
    };
    uint32_t res;
    SD_PUSH_REQUEST(sd_q, request, res);

    return res;
}

FRESULT sd_closedir(SD_Dir_Handle handle) {
    SD_Request request = {
        .op = SD_REQUEST_CLOSEDIR,
        .args.closedir = {
            .handle = handle,
        },
    };
    uint32_t res;
    SD_PUSH_REQUEST(sd_q, request, res);

    return res;
}

static void sd_serve_music(SD_Request *request) {
    (void)request;
    return;
}

static void sd_serve_generic(SD_Request *request) {
    switch (request->op) {
    default: {
        xTaskNotifyIndexed(request->caller, NOTIFY_SD, FR_INVALID_PARAMETER, eSetValueWithOverwrite);
        break;
    }

    case SD_REQUEST_OPENDIR: {
        uint8_t index = sd_dir_handle_get_index(request->args.opendir.handle);

        FRESULT res = f_opendir(&sd_dir_pool[index], request->args.opendir.path);
        xTaskNotifyIndexed(request->caller, NOTIFY_SD, (uint32_t)res, eSetValueWithOverwrite);
        break;
    }

    case SD_REQUEST_READDIR: {
        uint8_t index = sd_dir_handle_get_index(request->args.readdir.handle);

        FRESULT res = f_readdir(&sd_dir_pool[index], request->args.readdir.fno);
        xTaskNotifyIndexed(request->caller, NOTIFY_SD, (uint32_t)res, eSetValueWithOverwrite);

        break;
    }

    case SD_REQUEST_CLOSEDIR: {
        uint8_t index = sd_dir_handle_get_index(request->args.closedir.handle);
        FRESULT res = f_closedir(&sd_dir_pool[index]);
        xTaskNotifyIndexed(request->caller, NOTIFY_SD, (uint32_t)res, eSetValueWithOverwrite);
        break;
    }

    case SD_REQUEST_OPEN: {
        uint8_t index = sd_handle_get_index(request->args.open.handle);

        FRESULT res = f_open(&sd_fil_pool[index], request->args.open.path, (int)request->args.open.mode);
        xTaskNotifyIndexed(request->caller, NOTIFY_SD, (uint32_t)res, eSetValueWithOverwrite);

        break;
    }

    case SD_REQUEST_READ: {
        uint8_t index = sd_handle_get_index(request->args.read.handle);
        UINT bytes_read;
        FRESULT res = f_read(&sd_fil_pool[index], request->args.read.dst, request->args.read.size, &bytes_read);
        if (request->args.read.size != bytes_read) {
            res = FR_INVALID_PARAMETER;
        }
        request->bytes_read = bytes_read;
        xTaskNotifyIndexed(request->caller, NOTIFY_SD, (uint32_t)res, eSetValueWithOverwrite);

        break;
    }

    case SD_REQUEST_SEEK: {
        uint8_t index = sd_handle_get_index(request->args.seek.handle);

        FRESULT res = f_lseek(&sd_fil_pool[index], request->args.seek.offset);
        xTaskNotifyIndexed(request->caller, NOTIFY_SD, (uint32_t)res, eSetValueWithOverwrite);
        break;
    }

    case SD_REQUEST_CLOSE: {
        uint8_t index = sd_handle_get_index(request->args.close.handle);

        FRESULT res = f_close(&sd_fil_pool[index]);
        xTaskNotifyIndexed(request->caller, NOTIFY_SD, (uint32_t)res, eSetValueWithOverwrite);
        break;
    }
    }
}

FRESULT sd_init(void) {
    sd_music_q = xQueueCreate(5, sizeof(SD_Request *));
    sd_q = xQueueCreate(5, sizeof(SD_Request *));

    if (xTaskCreate(sd_task, "sd_task", 512, NULL, 5, &sd_task_handle) == pdFAIL) {
        vQueueDelete(sd_music_q);
        vQueueDelete(sd_q);
        sd_q = NULL;
        sd_music_q = NULL;
        return FR_NO_FILESYSTEM;
    }

    return FR_OK;
}
