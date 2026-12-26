ENTRY(entry)

SECTIONS
{
    . = 0;

    .text : {
        *(.text.entry)      /* main goes first */
        *(.text .text.*)
    }
    .rodata : { *(.rodata .rodata.*) }
    .data   : { *(.data .data.*) }
    .bss    : { *(.bss .bss.*) *(COMMON) }
}