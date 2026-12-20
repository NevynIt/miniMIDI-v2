#pragma once
#include "image.hpp"
#include "boot/picoboot_constants.h"
#include "pico/bootrom.h"
#include "pico/runtime.h"
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "hardware/structs/watchdog.h"
#include "hardware/sync.h"
#ifndef R80_LOADER
#include "pico/multicore.h"
#endif
namespace r80 {
static_assert(PICO_RP2350 && !PICO_RP2350A && PICO_FLASH_SIZE_BYTES == 16 * 1024 * 1024);
static_assert(FLASH_PAGE_SIZE == page && FLASH_SECTOR_SIZE == sector);
constexpr unsigned guardMs = 10000;
static_assert(guardMs * 1000 <= WATCHDOG_LOAD_BITS);
[[noreturn]] inline void reset(bool bootsel) {
    if (bootsel)
        rom_reset_usb_boot(0, 0);
    if (rom_reboot(REBOOT2_FLAG_REBOOT_TYPE_NORMAL, 10, 0, 0) != 0)
        rom_reset_usb_boot(0, 0);
    for (;;)
        tight_loop_contents();
}
// Keep the ROM's destination in watchdog scratch intact when refreshing.
inline void armGuard(bool testing) {
    if (rom_reboot(testing ? REBOOT2_FLAG_REBOOT_TYPE_NORMAL : REBOOT2_FLAG_REBOOT_TYPE_BOOTSEL, guardMs, 0,
                   0) != 0 ||
        !(watchdog_hw->ctrl & WATCHDOG_CTRL_ENABLE_BITS))
        reset(true);
}
inline void feed() {
    watchdog_hw->load = guardMs * 1000;
}
struct Flash {
    const Byte* at(unsigned off) const { return reinterpret_cast<const Byte*>(XIP_BASE + off); }
    bool write(unsigned off, const Byte* src, unsigned length, bool erase) {
        if (off >= 0x400000 || (off % page) || (length % page) || (erase && off % sector) || length > sector)
            return false;
        bool permitted = false;
        for (unsigned slot = 0; slot < 2; slot++) {
            if (off >= meta(slot) && off + length <= meta(slot) + sector)
                permitted = true;
#ifndef R80_LOADER
            if (base(slot) != R80_OFFSET && off >= base(slot) && off + length <= base(slot) + capacity)
                permitted = true;
#endif
        }
        if (!permitted)
            return false;
#ifndef R80_LOADER
        if (!multicore_lockout_start_timeout_us(200000))
            return false;
#endif
        const auto irq = save_and_disable_interrupts();
        if (erase)
            flash_range_erase(off, sector);
        if (length)
            flash_range_program(off, src, length);
        restore_interrupts(irq);
#ifndef R80_LOADER
        if (!multicore_lockout_end_timeout_us(200000))
            reset(true);
#endif
        if (length)
            return !memcmp(at(off), src, length);
        for (unsigned i = 0; i < sector; i++)
            if (at(off)[i] != 0xff)
                return false;
        return true;
    }
};
} // namespace r80
