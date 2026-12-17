ENTRY(exercise)
MEMORY {
   ROM(rx) : ORIGIN = 0x10000000, LENGTH = 2M
   SRAM(rwx) : ORIGIN = 0x20000000, LENGTH = 248K
}
SECTIONS {
 .text : { *(.text*) *(.rodata*) *(.init*) *(.fini*) } > ROM
 .ARM.extab : { *(.ARM.extab*) } > ROM
 .ARM.exidx : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } > ROM
 .data : { *(.data*) } > SRAM
 .bss : { *(.bss*) *(COMMON) . = ALIGN(8); end = .; } > SRAM
}
