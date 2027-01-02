/* The game's side: big-endian code that the app carries inside its own, and data in memory that the app asks for. */
ENTRY(game_entries)
SECTIONS
{
    . = 0x00102000;
    .entries : { KEEP(*(.entries)) }
    .text : { *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4); }
    . = 0x0A000000;
    .data : { KEEP(*(.hosttable)) *(.data .data.* .sdata .sdata.* .sdata2) . = ALIGN(32); }
    .bss (NOLOAD) : { *(.sbss .sbss.* .bss .bss.* COMMON) . = ALIGN(4096); game_end = .; }
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.note*) }
}
