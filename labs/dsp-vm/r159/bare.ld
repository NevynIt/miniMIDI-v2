ENTRY(start)
MEMORY {
   ROM(rx) : ORIGIN = 0x10000000, LENGTH = 64K
   RAM(rw) : ORIGIN = 0x20000000, LENGTH = 12K
}
SECTIONS {
 .text : { *(.text*) *(.rodata*) } > ROM
 .ARM.exidx : { *(.ARM.exidx*) } > ROM
 .init_array : { __begin = .; KEEP(*(.init_array*)) __end = .; } > ROM
 .data : { *(.data*) } > RAM
 .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM
 ASSERT(SIZEOF(.data) == 0, "Startup copy not supported")
 ASSERT(SIZEOF(.bss) <= 8192, "Leave at least 4 KiB stack")
}
