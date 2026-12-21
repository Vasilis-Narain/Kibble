/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include "sd.h"
#include "mem_sections.h"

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
            const char *path;
            uint32_t src_offset;
            void *dst;
            uint32_t size;
        } load;
        struct {
            SD_Fil_Handle handle;
        } close;
        struct {
            uint16_t handle;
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
    FRESULT ff_res;
    uint32_t bytes_read;
    volatile bool done;
} SD_Request;

// static FIL sd_music;
// TODO(vasilis): think about where these should be (DMANOCACHE, AXI)
static AXI_BSS FIL sd_other;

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

static xTaskHandle sd_task_handle;

static void sd_serve_music(SD_Request *request);
static void sd_serve_generic(SD_Request *request);

static void sd_task(void *params) {
    (void)params;
    f_mount(&sd_fs, "", 1);
    SD_Request request = {0};
    SD_Request *ptr;

    for (;;) {
        // long wait
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            // music wait (0 timeout)
            if (xQueueReceive(sd_music_q, &ptr, 0) == pdPASS) {
                // serve music
                sd_serve_music(ptr);
            } else if (xQueueReceive(sd_q, &ptr, 0) == pdPASS) {
                // serve other
                sd_serve_generic(ptr);
            } else {
                break;
            }
        }
    }
}

SD_Dir_Handle sd_opendir(const char *path) {
    SD_Dir_Handle handle = sd_dir_pool_alloc();

    if (handle == SD_HANDLE_ERROR) return handle;

    SD_Request request = {
        .op = SD_REQUEST_OPENDIR,
        .args.opendir = {
            .handle = (uint16_t)handle,
            .path = path,
        },
        .ff_res = FR_OK,
    };
    SD_Request *const ptr = &request;

    (void)xQueueSend(sd_q, &ptr, 0);
    xTaskNotifyGive(sd_task_handle);

    while (!request.done && (request.ff_res == FR_OK)) {}

    return handle;
}

void sd_readdir(SD_Dir_Handle handle, FILINFO *fno) {

    if (handle == SD_HANDLE_ERROR) return;

    SD_Request request = {
        .op = SD_REQUEST_READDIR,
        .args.readdir = {
            .handle = handle,
            .fno = fno,
        },
        .ff_res = FR_OK,
    };
    SD_Request *const ptr = &request;

    (void)xQueueSend(sd_q, &ptr, 0);
    xTaskNotifyGive(sd_task_handle);

    while (!request.done && (request.ff_res == FR_OK)) {}

    return;
}

SD_Fil_Handle sd_open(const char *path, SD_Open_Mode mode) {
    SD_Fil_Handle handle = sd_fil_pool_alloc();

    if (handle == SD_HANDLE_ERROR) return handle;

    SD_Request request = {
        .op = SD_REQUEST_OPEN,
        .args.open = {
            .handle = handle,
            .path = path,
            .mode = mode,
        },
        .ff_res = FR_OK,
    };
    SD_Request *const ptr = &request;

    (void)xQueueSend(sd_q, &ptr, 0);
    xTaskNotifyGive(sd_task_handle);

    while (!request.done && (request.ff_res == FR_OK)) {}

    // TODO(vasilis): handle error maybe?

    return handle;
}

void sd_seek(SD_Fil_Handle handle, uint32_t offset) {
    if (handle == SD_HANDLE_ERROR) return;

    SD_Request request = {
        .op = SD_REQUEST_SEEK,
        .args.seek = {
            .handle = handle,
            .offset = offset,
        },
        .ff_res = FR_OK,
    };
    SD_Request *const ptr = &request;

    (void)xQueueSend(sd_q, &ptr, 0);
    xTaskNotifyGive(sd_task_handle);

    while (!request.done && (request.ff_res == FR_OK)) {}
}

void sd_read_blocking(SD_Fil_Handle handle, void *dst, uint32_t size) {
    SD_Request request = {
        .op = SD_REQUEST_READ_BLOCKING,
        .args.read = {
            .handle = handle,
            .dst = dst,
            .size = size,
        },
        .ff_res = FR_OK,
    };
    SD_Request *const ptr = &request;

    (void)xQueueSend(sd_q, &ptr, 0);
    xTaskNotifyGive(sd_task_handle);

    while (!request.done && (request.ff_res == FR_OK)) {}
}

void sd_load(const char *path, uint32_t src_offset, void *dst, uint32_t size) {
    SD_Request request = {
        .op = SD_REQUEST_LOAD,
        .args.load = {
            .path = path,
            .dst = dst,
            .src_offset = src_offset,
            .size = size,
        },
        .ff_res = FR_OK,
    };
    SD_Request *const ptr = &request;

    (void)xQueueSend(sd_q, &ptr, 0);
    xTaskNotifyGive(sd_task_handle);

    while (!request.done && (request.ff_res == FR_OK)) {}

    // TODO(vasilis): handle error maybe?
}

void sd_close(SD_Fil_Handle handle) {
    SD_Request request = {
        .op = SD_REQUEST_CLOSE,
        .args.close = {
            .handle = handle,
        },
        .ff_res = FR_OK,
    };

    SD_Request *const ptr = &request;

    (void)xQueueSend(sd_q, &ptr, 0);
    xTaskNotifyGive(sd_task_handle);

    while (!request.done && (request.ff_res == FR_OK)) {}
}

void sd_closedir(SD_Dir_Handle handle) {
    SD_Request request = {
        .op = SD_REQUEST_CLOSEDIR,
        .args.close = {
            .handle = handle,
        },
        .ff_res = FR_OK,
    };
    SD_Request *const ptr = &request;

    (void)xQueueSend(sd_q, &ptr, 0);
    xTaskNotifyGive(sd_task_handle);

    while (!request.done && (request.ff_res == FR_OK)) {}
}

#define SD_CHUNK_SIZE 512

static void sd_serve_music(SD_Request *request) {
    (void)request;
    return;
}

static void sd_serve_generic(SD_Request *request) {
    switch (request->op) {
    default:
        break;

    case SD_REQUEST_OPENDIR: {
        uint8_t index = sd_dir_handle_get_index(request->args.opendir.handle);

        FRESULT res = f_opendir(&sd_dir_pool[index], request->args.opendir.path);
        if (res != FR_OK) {
            request->ff_res = res;
        } else {
            request->done = true;
        }
        break;
    }

    case SD_REQUEST_READDIR: {
        uint8_t index = sd_dir_handle_get_index(request->args.readdir.handle);

        FRESULT res = f_readdir(&sd_dir_pool[index], request->args.readdir.fno);
        if (res != FR_OK) {
            request->ff_res = res;
        } else {
            request->done = true;
        }

        break;
    }

    case SD_REQUEST_CLOSEDIR: {
        uint8_t index = sd_dir_handle_get_index(request->args.closedir.handle);
        FRESULT res = f_closedir(&sd_dir_pool[index]);
        if (res != FR_OK) {
            request->ff_res = res;
        } else {
            request->done = true;
        }
        break;
    }

    case SD_REQUEST_OPEN: {
        uint8_t index = sd_handle_get_index(request->args.open.handle);

        FRESULT res = f_open(&sd_fil_pool[index], request->args.open.path, (int)request->args.open.mode);
        if (res != FR_OK) {
            request->ff_res = res;
        } else {
            request->done = true;
        }

        break;
    }

    case SD_REQUEST_READ_ASYNC: {
        break;
    }

    case SD_REQUEST_READ_BLOCKING: {
        uint8_t index = sd_handle_get_index(request->args.seek.handle);
        UINT bytes_read;
        FRESULT res = f_read(&sd_fil_pool[index], request->args.read.dst, request->args.read.size, &bytes_read);
        if (res != FR_OK) {
            request->ff_res = res;
        } else if (request->args.read.size != bytes_read) {
            request->ff_res = FR_INVALID_PARAMETER;
        } else {
            request->done = true;
        }

        break;
    }

    case SD_REQUEST_SEEK: {
        uint8_t index = sd_handle_get_index(request->args.seek.handle);

        FRESULT res = f_lseek(&sd_fil_pool[index], request->args.seek.offset);
        if (res != FR_OK) {
            request->ff_res = res;
        } else {
            request->done = true;
        }
        break;
    }

    case SD_REQUEST_CLOSE: {
        uint8_t index = sd_handle_get_index(request->args.close.handle);

        FRESULT res = f_close(&sd_fil_pool[index]);
        if (res != FR_OK) {
            request->ff_res = res;
        } else {
            request->done = true;
        }
        break;
    }

    case SD_REQUEST_LOAD: {
        FRESULT res = f_open(&sd_other, request->args.load.path, FA_READ);
        if (res != FR_OK) {
            request->ff_res = res;
        }

        if (request->args.load.src_offset + request->bytes_read > 0) {
            f_lseek(&sd_other, request->args.load.src_offset + request->bytes_read);
        }

        uint32_t bytes_left = request->args.load.size - request->bytes_read;
        if (bytes_left == 0) {
            request->ff_res = FR_INVALID_PARAMETER;
        }

        uint32_t bytes_to_read = (bytes_left > SD_CHUNK_SIZE) ? SD_CHUNK_SIZE : bytes_left;

        UINT bytes_read;
        res = f_read(&sd_other, request->args.load.dst + request->bytes_read, bytes_to_read, &bytes_read);
        if (res != FR_OK) {
            request->ff_res = res;
        }

        if (bytes_to_read != bytes_read) {
            request->ff_res = FR_INVALID_PARAMETER;
        }

        request->bytes_read += bytes_read;
        f_close(&sd_other);

        if (request->bytes_read < request->args.load.size) {
            xQueueSendToFront(sd_q, &request, 0);
        } else {
            request->done = true;
        }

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
