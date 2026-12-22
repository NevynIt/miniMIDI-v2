/* CPU simulation only. The media region is an external test fixture. */
ENTRY(start)
MEMORY {
   ROM(rx) : ORIGIN = 0x10000000, LENGTH = 128K
   RAM(rw) : ORIGIN = 0x20000000, LENGTH = 40K
   MEDIA(rw) : ORIGIN = 0x11000000, LENGTH = 8M
}
SECTIONS {
 .text : { *(.text*) *(.rodata*) } > ROM
 .ARM.exidx : { *(.ARM.exidx*) } > ROM
 .init_array : { __begin = .; KEEP(*(.init_array*)) __end = .; } > ROM
 .data : { *(.data*) } > RAM
 .bss (NOLOAD) : { *(.bss*) *(COMMON) } > RAM
 .media (NOLOAD) : { *(.media*) } > MEDIA
 ASSERT(SIZEOF(.data) == 0, "Startup copy not supported")
 ASSERT(SIZEOF(.bss) <= 32768, "Keep 8 KiB for stack")
}
