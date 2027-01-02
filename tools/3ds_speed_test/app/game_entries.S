// The way from the game's side to the app's and back. The processor changes its byte order between them.
    .syntax unified
    .arm
    .section .entries, "ax", %progbits
    .global game_entries
game_entries: // the app jumps to these by their numbers; main.c has the list
    b game_boot
    b game_update
    b game_draw
    b game_getState
    b game_setOption
#ifdef GRAPHICS
    b gfx_setMemory
    b gfx_startPicture
    b gfx_endPicture
    b gfx_getCount
#endif

    .macro tohost name, slot
    .global \name
    .type \name, %function
\name:
    push {r4, lr}
    ldr r12, =hostTable
    setend le
    ldr r12, [r12, #\slot * 4]
    blx r12
    setend be
    pop {r4, pc}
    .endm
    tohost host_print, 0
    tohost host_stop, 1
    tohost host_read, 2
    tohost host_split, 3
    .ltorg

    .section .hosttable, "aw", %progbits // the app writes its functions' addresses here
hostTable:
    .space 32
