#!/bin/sh
#
#SPDX-FileCopyrightText: 2026 Vasilis Narain
#
#SPDX-License-Identifier: MIT
#

arm-none-eabi-gcc -c -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -g -ffunction-sections -fdata-sections -I../../src/api game_start.c -o game_start.o

arm-none-eabi-gcc -c -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -g -ffunction-sections -fdata-sections -I../../src/api game_main.c -o game_main.o

arm-none-eabi-gcc -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -nostartfiles -T game.ld -Wl,--gc-sections -Wl,-Map=game_main.map game_start.o game_main.o -o skibidi.elf

arm-none-eabi-objcopy -O binary skibidi.elf skibidi.bin
