/*SPDX-FileCopyrightText: 2026 Vasilis Narain */
/*                                            */
/*SPDX-License-Identifier: MIT                */
/*                                            */
/* game.ld - default linker script            */
ENTRY(_game_start)

MEMORY
{
    GAME (rwx) : ORIGIN = 0x24040000, LENGTH = 384K
}

SECTIONS
{
    /* Magic number + version + CRC(?) */
    .game_header :
    {
        KEEP(*(.game_header))
    } > GAME

    .text : 
    {
        *(.text*)
    } > GAME

    .rodata :
    {
        . = ALIGN(4);
        *(.rodata*)
    } > GAME

    .data :
    {
        . = ALIGN(4);
        *(.data*)
        . = ALIGN(4);
        __image_end = .;
    } > GAME

    __image_size = __image_end - ORIGIN(GAME);

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > GAME

    __bss_size = __bss_end - __bss_start;

    /DISCARD/ :
    {
        libc.a:* ( * )
        libm.a:* ( * )
        libgcc.a:* ( * )
    }
}
