/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef KIBBLE_SD_H
#define KIBBLE_SD_H

#include "ff.h"
#include <stdbool.h>

// TODO(vasilis): add opendir / readdir
typedef enum {
    SD_REQUEST_OPEN = 0,
    SD_REQUEST_SEEK,
    SD_REQUEST_READ_BLOCKING,
    SD_REQUEST_READ_ASYNC,
    SD_REQUEST_CLOSE,

    SD_REQUEST_OPENDIR,
    SD_REQUEST_READDIR,
    SD_REQUEST_CLOSEDIR,

    // Put the buff in the bag bro
    SD_REQUEST_LOAD,
} SD_Request_Op;

typedef enum {
    SD_OPEN_READ = FA_READ,
    SD_OPEN_WRITE = FA_WRITE,
    SD_OPEN_WRITE_ALWAYS = FA_WRITE | FA_CREATE_ALWAYS,
    SD_OPEN_WRITE_NEW = FA_WRITE | FA_CREATE_NEW,
} SD_Open_Mode;

#define SD_HANDLE_ERROR 0xFFFF
typedef uint16_t SD_Fil_Handle;
typedef uint16_t SD_Dir_Handle;

FRESULT sd_init(void);
void sd_det_irq_callback(void);

void sd_load(const char *path, uint32_t src_offset, void *dst, uint32_t size);
SD_Dir_Handle sd_opendir(const char *path);
void sd_readdir(SD_Dir_Handle dir, FILINFO *fno);
void sd_closedir(SD_Dir_Handle dir);
SD_Fil_Handle sd_open(const char *path, SD_Open_Mode mode);
void sd_seek(SD_Fil_Handle handle, uint32_t offset);
void sd_read_blocking(SD_Fil_Handle handle, void *dst, uint32_t size);
void sd_close(SD_Fil_Handle handle);

#endif /* KIBBLE_SD_H */
