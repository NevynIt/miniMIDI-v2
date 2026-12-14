ENTRY(_entry_point)
MEMORY {
    SRAM (rx) : ORIGIN = 0x20000000, LENGTH = 0x1000
}
PHDRS { code PT_LOAD FLAGS(5); }
SECTIONS {
    .text : { KEEP(*(.reset)) *(.text*) *(.rodata*) } > SRAM :code
    /DISCARD/ : { *(.comment) *(.note*) }
}
ASSERT(_entry_point == 0x20000000 || _entry_point == 0x20000001, "Unexpected SRAM entry")
ASSERT(SIZEOF(.text) <= 0x100, "Unexpectedly large helper")
