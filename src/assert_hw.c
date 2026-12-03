
/*
 * SPDX-FileCopyrightText: 2026 Vasilis Narain
 *
 * SPDX-License-Identifier: MIT
 */

#include <assert.h>
#include "main.h"

void __assert_func(const char *file, int line, const char *func, const char *expr) {
    __disable_irq();
    printf("ASSERT %s:%d %s: %s\n", file, line, func, expr);
    fflush(stdout);
    Error_Handler();
    for (;;) {}
}
