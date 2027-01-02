/* The game's side: big-endian code that the app carries inside its own, and data in memory that the app asks for. */
ENTRY(game_entries)
SECTIONS
{
    . = 0x00102000;
    .entries : { KEEP(*(.entries)) }
    .text : { *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4); }
    /* The drawing finds its way back from addresses without their top 6 bits, so all of it lies between two multiples of 64 MB. */
    . = 0x09800000; /* GAME_DATA in game.h */
    game_start = .;
    .data : { KEEP(*(.hosttable)) *(.data .data.* .sdata .sdata.* .sdata2) . = ALIGN(32); }
    .bss (NOLOAD) : { *(.sbss .sbss.* .bss .bss.* COMMON) . = ALIGN(4096); game_end = .; }
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) }
}
ASSERT(game_end <= 0x0C000000, "the game's memory goes past 64 MB, and gameAddress in gfx/draw.h needs the top bits")
