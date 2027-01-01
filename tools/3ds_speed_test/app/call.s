@ callGame(a, b, entry): runs a function of the game's side, in its byte order
    .arm
    .text
    .global callGame
    .type callGame, %function
callGame:
    push {r4, lr}
    setend be
    blx r2
    setend le
    pop {r4, pc}

    .section .gamecode, "ax", %progbits
    .incbin "code.bin"
    .section .rodata
    .global gameData, gameDataEnd
    .balign 4
gameData:
    .incbin "data.bin"
gameDataEnd:
