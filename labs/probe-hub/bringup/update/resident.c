// Adapted from Stack Boot R41/full and R73. One immutable-by-protocol
// recovery program, one manifest sector, an application and temporary staging.
#include "service.h"
#include "hardware/uart.h"
#include "mbedtls/sha256.h"

_Static_assert(PICO_RP2040 && PICO_FLASH_SIZE_BYTES == MM_LIMIT, "2 MiB RP2040 layout");
_Static_assert(FLASH_SECTOR_SIZE == MM_SECTOR && FLASH_PAGE_SIZE == 256, "flash geometry");
enum { Offer = 66, MaxFrame = 7 + MM_SECTOR };
static uint8_t frame[MaxFrame], buf[MM_SECTOR];
static const uint8_t layout[16] = MM_LAYOUT;
static const char feature[] = MM_FEATURE;

static uint16_t u16(const uint8_t *p) { return ((unsigned)p[0] << 8) | p[1]; }
static uint16_t crc(const uint8_t *p, unsigned n) {
    uint16_t c = 0xffff;
    while (n--) {
        c ^= (uint16_t)*p++ << 8;
        for (int i = 0; i < 8; i++)
            c = (c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1;
    }
    return c;
}
static void seal(uint8_t *p, unsigned n) {
    uint16_t c = crc(p, n - 2);
    p[n - 2] = c >> 8;
    p[n - 1] = c;
}
static unsigned count(const uint8_t *o, const char *uid) {
    unsigned n = u16(o + 32);
    if (memcmp(o, layout, 16) || memcmp(o + 16, uid, 16) || !n || n > MM_SECTORS)
        return 0;
    return n;
}
static unsigned installed(const char *uid) {
    const uint8_t *p = mm_at(MM_META);
    return crc(p, FLASH_PAGE_SIZE) == 0 ? count(p, uid) : 0;
}
static bool valid(unsigned off, unsigned n, const uint8_t *o) {
    if (!n || n > MM_SECTORS || off < MM_BASE || off > MM_LIMIT - n * MM_SECTOR)
        return false;
    const uint8_t *p = mm_at(off);
    const uint32_t *v = (const uint32_t *)(p + 256);
    if (v[0] < 0x20000008 || v[0] > 0x20042000 || (v[0] & 7) || !(v[1] & 1) ||
        v[1] < XIP_BASE + MM_BASE + 257 || v[1] >= XIP_BASE + MM_BASE + n * MM_SECTOR)
        return false;
    bool marker = false;
    for (unsigned i = 0; i + sizeof feature <= n * MM_SECTOR; i++) {
        if (!(i & 0xffff))
            watchdog_update();
        if (p[i] == feature[0] && !memcmp(p + i, feature, sizeof feature)) {
            marker = true;
            break;
        }
    }
    if (!marker)
        return false;
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    int err = mbedtls_sha256_starts_ret(&ctx, 0);
    for (unsigned i = 0; i < n && !err; i++) {
        watchdog_update();
        err = mbedtls_sha256_update_ret(&ctx, p + i * MM_SECTOR, MM_SECTOR);
    }
    uint8_t hash[32];
    if (!err)
        err = mbedtls_sha256_finish_ret(&ctx, hash);
    mbedtls_sha256_free(&ctx);
    return !err && !memcmp(hash, o + 34, 32);
}

static bool invalidate(void) {
    watchdog_update();
    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(MM_META, MM_SECTOR);
    restore_interrupts(irq);
    return mm_tagged(0, 255) && mm_tagged(1, 255) && mm_tagged(2, 255);
}
static bool store(unsigned off, const uint8_t *src) {
    if (off < MM_BASE || off > MM_LIMIT - MM_SECTOR || off % MM_SECTOR)
        return false;
    watchdog_update();
    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(off, MM_SECTOR);
    flash_range_program(off, src, MM_SECTOR);
    restore_interrupts(irq);
    return !memcmp(mm_at(off), src, MM_SECTOR);
}
static bool activate(unsigned src, unsigned n, const uint8_t *offer) {
    if (!invalidate())
        return false;
    // The staged image is above its destination. Copy low to high even if
    // the two spans overlap. Never pass a flash pointer to flash_range_program.
    for (unsigned i = 0; src != MM_BASE && i < n; i++) {
        memcpy(buf, mm_at(src + i * MM_SECTOR), MM_SECTOR);
        if (!store(MM_BASE + i * MM_SECTOR, buf))
            return false;
    }
    if (!valid(MM_BASE, n, offer))
        return false;
    memset(buf, 255, FLASH_PAGE_SIZE);
    memcpy(buf, offer, Offer);
    seal(buf, FLASH_PAGE_SIZE);
    uint32_t irq = save_and_disable_interrupts();
    flash_range_program(MM_META, buf, FLASH_PAGE_SIZE);
    restore_interrupts(irq);
    return !memcmp(mm_at(MM_META), buf, FLASH_PAGE_SIZE);
}
static void restart(void) {
    uart_tx_wait_blocking(uart0);
    watchdog_reboot(0, 0, 20);
    for (;;)
        tight_loop_contents();
}

void mm_boot(const char *uid, bool forced) {
    unsigned n = installed(uid);
    if (forced || !n || !valid(MM_BASE, n, mm_at(MM_META)))
        return;
    bool trial = mm_tagged(1, 255) && mm_tagged(2, 255);
    if (!trial && !(mm_tagged(1, MM_TRIAL) && mm_tagged(2, MM_HEALTHY)))
        return;
    // A powered board can be held in maintenance across reset even if the
    // application never reaches its own UART handler.
    const char key[] = "update\n";
    unsigned k = 0;
    uint32_t start = time_us_32();
    while (time_us_32() - start < 800000) {
        watchdog_update();
        if (uart_is_readable(uart0)) {
            int c = uart_getc(uart0);
            k = c == key[k] ? k + 1 : (c == key[0] ? 1u : 0u);
            if (k == sizeof key - 1)
                return;
        }
    }
    if (trial && !mm_mark(1, MM_TRIAL))
        return;
    // R41 launch sequence. Only core 0 is running. USB has not started yet.
    const uint32_t *v = (const uint32_t *)mm_at(MM_BASE + 256);
    uint32_t sp = v[0], pc = v[1];
    watchdog_update();
    (void)save_and_disable_interrupts();
    *(volatile uint32_t *)0xe000e010 = 0;
    *(volatile uint32_t *)0xe000e180 = 0xffffffff;
    *(volatile uint32_t *)0xe000e280 = 0xffffffff;
    *(volatile uint32_t *)0xe000ed94 = 0;
    *(volatile uint32_t *)0xe000ed08 = (uintptr_t)v;
    __asm volatile("msr msp, %0\n dsb\n isb\n cpsie i\n bx %1" ::"r"(sp), "r"(pc) : "memory");
    __builtin_unreachable();
}

// R73 frame and 60-byte receipt. Never parse candidate bytes as console text.
static void reply(const char *text) {
    uint8_t msg[60] = {frame[0], frame[1]};
    memcpy(msg + 2, text, strlen(text));
    seal(msg, sizeof msg);
    uart_write_blocking(uart0, msg, sizeof msg);
}
static bool receive(uint8_t *dst, unsigned len) {
    uint32_t start = time_us_32();
    for (unsigned i = 0; i < len;) {
        if (time_us_32() - start > 5000000)
            return false;
        watchdog_update();
        if (!uart_is_readable(uart0))
            continue;
        unsigned data = uart_get_hw(uart0)->dr;
        if (data & 0xf00)
            return false;
        dst[i++] = (uint8_t)data;
    }
    return true;
}
void mm_transfer(const char *uid) {
    uint8_t offer[Offer] = {0};
    unsigned n = 0, next = 0, src = 0, serial = 1;
    bool verified = false;
    uart_puts(uart0, "READY\n");
    for (;;) {
        uint8_t header[4];
        if (!receive(header, 4) || memcmp(header, "Us", 2))
            break;
        unsigned len = u16(header + 2);
        if (len < 5 || len > MaxFrame || !receive(frame, len) || crc(frame, len) ||
            u16(frame) != serial++)
            break;
        unsigned cmd = frame[2];
        if (!n && (cmd == 'B' || cmd == 'X') && len == Offer + 5) {
            memcpy(offer, frame + 3, Offer);
            n = count(offer, uid);
            if (!n)
                break;
            src = MM_LIMIT - n * MM_SECTOR;
            if (installed(uid) + n > MM_SECTORS) {
                if (cmd != 'X') {
                    reply("NEED SPACE");
                    break;
                }
                if (!invalidate())
                    break;
                src = MM_BASE;
            }
            reply("READY");
        } else if (n && cmd == 'D' && len == MaxFrame && next < n && u16(frame + 3) == next) {
            memcpy(buf, frame + 5, MM_SECTOR);
            if (!store(src + next * MM_SECTOR, buf))
                break;
            ++next;
            reply("ACK");
        } else if (n && len == Offer + 5 && !memcmp(frame + 3, offer, Offer) && next == n) {
            if (cmd == 'H' && valid(src, n, offer)) {
                verified = true;
                reply("VERIFIED");
            } else if (cmd == 'G' && verified && activate(src, n, offer)) {
                reply("BOOT");
                break;
            } else
                break;
        } else
            break;
    }
    restart();
}
