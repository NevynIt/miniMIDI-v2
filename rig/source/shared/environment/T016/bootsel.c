#include "pico/bootrom.h"

__attribute__((noreturn)) void t016_enter_bootsel(void) {
    // Official SDK RP2040 ROM table lookup, with no board gpio and no USB MSC.
    rom_reset_usb_boot_fn boot = (rom_reset_usb_boot_fn) rom_func_lookup_inline(ROM_FUNC_RESET_USB_BOOT);
    if (boot) boot(0, 1);
    // A missing ROM entry is a halted-progress failure, not a fallback reset.
    for (;;) __asm volatile ("wfi");
}
