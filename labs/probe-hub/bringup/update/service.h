#pragma once
// Application side of the miniMIDI UART update contract for RP2040.
// Include in one source file on core 0. Keep UART0 available at 115200 8N1.
#include "pico/binary_info.h"
#include "pico/stdlib.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "hardware/structs/watchdog.h"
#include <string.h>

#define MM_LAYOUT "MM-RP2040-V1"
#define MM_FEATURE "miniMIDI-UART-v1:RP2040:10010000"
#define MM_ENTER 0x4d4d5531u
#define MM_META 0xf000u
#define MM_BASE 0x10000u
#define MM_LIMIT 0x200000u
#define MM_SECTOR 4096u
#define MM_SECTORS ((MM_LIMIT - MM_BASE) / MM_SECTOR)
#define MM_TRIAL 0x53
#define MM_HEALTHY 0x48

static inline const uint8_t *mm_at(unsigned off) { return (const uint8_t *)(XIP_BASE + off); }

static inline bool mm_tagged(unsigned page, uint8_t tag) {
    const uint8_t *p = mm_at(MM_META + page * FLASH_PAGE_SIZE);
    for (unsigned i = 0; i < FLASH_PAGE_SIZE; ++i)
        if (p[i] != tag)
            return false;
    return true;
}

static inline bool mm_mark(unsigned page, uint8_t tag) {
    if ((page != 1 && page != 2) || !mm_tagged(page, 0xff))
        return false;
    uint8_t buf[FLASH_PAGE_SIZE];
    memset(buf, tag, sizeof buf);
    const uint32_t irq = save_and_disable_interrupts();
    flash_range_program(MM_META + page * FLASH_PAGE_SIZE, buf, sizeof buf);
    restore_interrupts(irq);
    return mm_tagged(page, tag);
}

// A normal watchdog reboot clears scratch[4]. The resident consumes this separate intent once.
static inline void mm_request_update(void) {
    watchdog_hw->scratch[2] = MM_ENTER;
    watchdog_reboot(0, 0, 10);
    for (;;)
        tight_loop_contents();
}

#ifndef MM_RESIDENT
bi_decl(bi_program_feature(MM_FEATURE));
// Call only after UART recovery works, before starting core 1 or any DMA.
static inline bool mm_confirm_boot(void) {
    if (!mm_tagged(1, MM_TRIAL))
        return false;
    return mm_tagged(2, MM_HEALTHY) || mm_mark(2, MM_HEALTHY);
}
#else
void mm_boot(const char *uid, bool forced);
void mm_transfer(const char *uid);
#endif
