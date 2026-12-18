ENTRY(entry)
SECTIONS {
    . = 0x20000000;
    .text : { KEEP(*(.entry)) *(.text*) *(.rodata*) }
    ASSERT(SIZEOF(.text)<0xf00, "SRAM command block collision")
}
