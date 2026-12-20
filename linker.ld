OUTPUT_FORMAT(elf64-x86-64)
ENTRY(kmain)

PHDRS {
    text    PT_LOAD FLAGS(5);
    rodata  PT_LOAD FLAGS(4);
    data    PT_LOAD FLAGS(6);
    prog    PT_LOAD FLAGS(7);
}

SECTIONS {
    . = 0xffffffff80000000;
    .text   : { *(.text .text.*) }   :text
    . = ALIGN(4K);
    .rodata : { *(.rodata .rodata.*) } :rodata
    . = ALIGN(4K);
    .data   : { *(.data .data.*) }   :data
    .bss    : { *(.bss .bss.*) *(COMMON) } :data
    . = ALIGN(4096);
    .progbuf : {
        *(.progbuf)
    } :prog
}