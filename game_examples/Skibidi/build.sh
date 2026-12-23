#!/bin/sh
#
#SPDX-FileCopyrightText: 2026 Vasilis Narain
#
#SPDX-License-Identifier: MIT
#

arm-none-eabi-gcc -c -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -g -ffunction-sections -fdata-sections -I../../src/api src/game_start.c -o build/game_start.o

arm-none-eabi-gcc -c -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -O2 -g -ffunction-sections -fdata-sections -I../../src/api src/game_main.c -o build/game_main.o

arm-none-eabi-gcc -mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard -nostartfiles -T game.ld -Wl,--gc-sections -Wl,-Map=build/game_main.map build/game_start.o build/game_main.o -o build/skibidi.elf

arm-none-eabi-objcopy -O binary build/skibidi.elf build/skibidi.bin
