ENTRY(start)
MEMORY { WORK (rwx) : ORIGIN = 0x20020100, LENGTH = 0x9f00 }
SECTIONS {
 .text : { *(.text*) *(.time_critical*) *(.rodata*) } >WORK
 .data : { *(.data*) } >WORK
 .bss : { *(.bss*) *(COMMON) } >WORK
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.eh_frame*) }
}
