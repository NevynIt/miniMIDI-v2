ENTRY(run)
SECTIONS {
 . = ORIGIN_SLOT;
 .text : { KEEP(*(.entry)) *(.text*) *(.rodata*) }
 ASSERT(SIZEOF(.text) <= 4096, "image too large")
}
