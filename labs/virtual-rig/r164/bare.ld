/* CPU simulation only. The media region is an external test fixture. */
ENTRY(start)
MEMORY {
   ROM(rx) : ORIGIN = 0x10000000, LENGTH = 512K
   RAM(rw) : ORIGIN = 0x20000000, LENGTH = 160K
   MEDIA(rw) : ORIGIN = 0x11000000, LENGTH = 8M
}
SECTIONS {
 .text : { *(.text*) *(.rodata*) } > ROM
 .ARM.exidx : { *(.ARM.exidx*) } > ROM
 .init_array : { __begin = .; KEEP(*(.init_array*)) __end = .; } > ROM
 .data : { __data_start = .; *(.data*) __data_end = .; } > RAM AT> ROM
 __data_src = LOADADDR(.data);
 .bss (NOLOAD) : { *(.bss*) *(COMMON) end = .; } > RAM
 .media (NOLOAD) : { *(.media*) } > MEDIA
 ASSERT(SIZEOF(.bss)+SIZEOF(.data) <= 131072, "Keep 32 KiB for stack")
}
