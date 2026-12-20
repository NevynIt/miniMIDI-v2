ENTRY(start35)
MEMORY {
   LIVE (rwx) : ORIGIN = 0x20000000, LENGTH = 64K
   HOST (rwx) : ORIGIN = 0x20010000, LENGTH = 320K
   CARD (rx) : ORIGIN = 0x10000000, LENGTH = 128K
}
SECTIONS {
  .arena (NOLOAD) : { KEEP(*(.arena)) } >LIVE
  .lookup : { KEEP(*(.rodata.packedLut)) } >CARD
  .gain : { KEEP(*(.entry.amp)) } >CARD
  .two : { KEEP(fm2.o(.entry.*)) fm2.o(.text* .rodata*) } >CARD
  .one : { KEEP(fm1.o(.entry.*)) fm1.o(.text* .rodata*) } >CARD
  .five : { KEEP(fm5.o(.entry.*)) fm5.o(.text* .rodata*) } >CARD
  .parallel : { KEEP(fm32.o(.entry.*)) fm32.o(.text* .rodata*) } >CARD
  .programs : { KEEP(scores.o(.rodata.patch_*)) } >CARD
  .sine : { KEEP(*(.rodata.*sine*table*)) } >CARD
  .interpreter : { KEEP(*(.entry.vm)) interpreter.o(.text* .rodata*) } >CARD
  .host : { KEEP(*(.hostAPI)) *(.text* .rodata* .data*) } >HOST
  .bss (NOLOAD) : { *(.bss* COMMON) } >HOST
  end = .;
  /DISCARD/ : { *(.ARM.exidx* .ARM.extab* .comment .note* .eh_frame*) }
}
