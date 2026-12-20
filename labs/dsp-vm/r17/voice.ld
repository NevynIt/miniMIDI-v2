ENTRY(play)
MEMORY { SLOT (rx) : ORIGIN = 0x2007d000, LENGTH = 2048 }
SECTIONS {
  .voice : {
    KEEP(*(.text.entry))
    *(.text*)
    . = ALIGN(4);
    samples = .;
    *(.rodata*)
    . = ALIGN(4);
  } > SLOT
  .forbidden : { KEEP(*(.data* .bss* COMMON .init* .fini* .got* .tdata* .tbss*)) } > SLOT
  ASSERT(SIZEOF(.forbidden) == 0, "module must be stateless")
  /DISCARD/ : { *(.ARM.exidx* .ARM.extab* .comment .note*) }
}
