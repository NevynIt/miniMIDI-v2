// RP2040 SRAM-only flash algorithm for stock OpenOCD, including parts
// unknown to OpenOCD 0.12. Derived from SDK hardware_flash (BSD-3-Clause).
// No vectors, startup code, C runtime, target USB, or persistent stub.
#include <stdint.h>
#define REG(addr) (*(volatile uint32_t *)(addr))
static inline uint16_t ROM16(uint32_t addr) {
    uint32_t v;
    __asm volatile("ldrh %0,[%1]" : "=r"(v) : "r"(addr));
    return v;
}
#define FN(a, b) lookup(table, (a) | ((b) << 8))
typedef void (*simple)(void);
typedef void (*erase_fn)(uint32_t, uint32_t, uint32_t, uint8_t);
typedef void (*write_fn)(uint32_t, const uint8_t *, uint32_t);
typedef uintptr_t (*lookup_fn)(uint16_t *, uint32_t);
typedef struct {
    uint32_t action, offset, length;
    uint8_t expected[8], uid[8];
    uint32_t result;
} Job;

__attribute__((section(".entry"), noreturn)) void entry(void) {
    __asm volatile("cpsid i");
    volatile Job *job = (volatile Job *)0x20000f00;
    lookup_fn lookup = (lookup_fn)(uintptr_t)ROM16(0x18);
    uint16_t *table = (uint16_t *)(uintptr_t)ROM16(0x14);
    simple connect = (simple)FN('I', 'F'), exit_xip = (simple)FN('E', 'X');
    simple flush = (simple)FN('F', 'C'), enter = (simple)FN('C', 'X');
    erase_fn erase = (erase_fn)FN('R', 'E');
    write_fn program = (write_fn)FN('R', 'P');
    job->result = 1;
    if (connect && exit_xip && flush && enter && erase && program) {
        connect();
        exit_xip();
        // Hold chip select low for 4Bh, four dummy bytes and the 64-bit UID.
        uint32_t ss = REG(0x4001800c) & ~0x300u;
        REG(0x4001800c) = ss | 0x200;
        unsigned diff = 0;
        for (unsigned i = 0; i < 13; ++i) {
            REG(0x18000060) = i ? 0 : 0x4b;
            while (!(REG(0x18000028) & 8)) {
            }
            uint8_t data = REG(0x18000060);
            if (i >= 5) {
                job->uid[i - 5] = data;
                diff |= data ^ job->expected[i - 5];
            }
        }
        REG(0x4001800c) = ss | 0x300;
        flush();
        uint32_t offset = job->offset, length = job->length;
        job->result = 2;
        if (!job->action)
            job->result = 0;
        else if (job->action == 1 && !diff && length && length <= 65536 &&
                 offset <= 0x200000 - length && !((offset | length) & 4095u)) {
            erase(offset, length, 4096, 0x20);
            program(offset, (const uint8_t *)0x20010000, length);
            flush();
            job->result = 0;
        }
        enter();
    }
    __asm volatile("bkpt #0");
    for (;;) {
    }
}
