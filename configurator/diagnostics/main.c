#include "hardware/i2c.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include <stdio.h>
#include <string.h>
#if !PICO_NO_FLASH
#error "Only build this diagnostic for RAM"
#endif
static char uid[17];
enum { BCLK = 8, FS = 9, FRAMES = 128 };
#if PICO_RP2040
#define BOARD "C"
#define EXPECT "50447350C057631C"
enum { TX = 5, RX = 4 };
#include "hardware/structs/ioqspi.h"
#include "hardware/structs/ssi.h"
// RP2040 no_flash SDK returns EE bytes. Read only the 4Bh UID before USB
// starts. The 13 response bytes fit in the 16-entry SSI FIFO.
static void identify(void) {
    rom_connect_internal_flash();
    rom_flash_exit_xip();
    volatile uint32_t *cs = &io_qspi_hw->io[1].ctrl;
    hw_write_masked(cs, GPIO_OVERRIDE_LOW << IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_BITS);
    for (int i = 0; i < 13; i++)
        ssi_hw->dr0 = i ? 0 : 0x4b;
    uint32_t start = time_us_32();
    while (ssi_hw->rxflr < 13 && time_us_32() - start < 10000) {
    }
    if (ssi_hw->rxflr == 13) {
        for (int i = 0; i < 5; i++)
            (void)ssi_hw->dr0;
        for (int i = 0; i < 8; i++) {
            unsigned byte = ssi_hw->dr0 & 255;
            uid[2 * i] = "0123456789ABCDEF"[byte >> 4];
            uid[2 * i + 1] = "0123456789ABCDEF"[byte & 15];
        }
    }
    hw_write_masked(cs, GPIO_OVERRIDE_HIGH << IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_LSB,
                    IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_BITS);
    rom_flash_flush_cache();
    rom_flash_enter_cmd_xip();
}
void __wrap_pico_get_unique_board_id_string(char *out, uint len) {
    if (len)
        snprintf(out, len, "%s", uid);
}
#elif PICO_RP2350 && !PICO_RP2350A
#define BOARD "A"
#define EXPECT "A1257247063E2178"
enum { TX = 4, RX = 5 };
static void identify(void) { pico_get_unique_board_id_string(uid, sizeof uid); }
static uint32_t lit_at;
static bool lit;
static bool write_panel(const uint8_t *bytes, int n) {
    return i2c_write_timeout_us(i2c0, 0x3c, bytes, n, false, 25000) == n;
}
static bool panel(bool show) {
    // Probe Hub R113 / R95 display setup, 128x64 horizontal addressing.
    const uint8_t init[] = {0,    0xae, 0xd5, 0x80, 0xa8, 63,   0xd3, 0,    0x40, 0x8d, 0x14,
                            0x20, 0,    0xa1, 0xc8, 0xda, 0x12, 0x81, 0x3f, 0xd9, 0xf1, 0xdb,
                            0x30, 0xa4, 0xa6, 0x21, 0,    127,  0x22, 0,    7};
    const uint8_t on[] = {0, 0xaf};
    i2c_init(i2c0, 100000);
    for (int p = 36; p <= 37; p++) {
        gpio_set_function(p, GPIO_FUNC_I2C);
        gpio_pull_up(p);
    }
    bool ok = write_panel(init, show ? sizeof init : 2);
    if (show && ok) {
        uint8_t page[129] = {0x40};
        for (int y = 0; y < 8 && ok; y++) {
            for (int x = 0; x < 128; x++)
                page[1 + x] = x < 64 || x >= 124 ? 255 : y == 0 ? 15 : y == 7 ? 240 : 0;
            ok = write_panel(page, sizeof page);
        }
        ok = ok && write_panel(on, sizeof on);
        lit_at = time_us_32();
    }
    lit = show && ok;
    i2c_deinit(i2c0);
    for (int p = 36; p <= 37; p++) {
        gpio_disable_pulls(p);
        gpio_deinit(p);
    }
    return ok;
}
#else
#error "Unsupported target"
#endif
// Two signed 16-bit slots per frame. Different ±1 sequences on GP4 and GP5.
static uint32_t marker(unsigned pin, unsigned f) {
    unsigned v = (pin == 4 ? 73 * f + 23 : 37 * f + 41);
    return ((v & 64) ? 0xffff0000u : 0x10000u) | ((v & 32) ? 65535 : 1);
}
#if PICO_RP2040
static bool edge(unsigned pin, bool high, uint32_t start, unsigned limit) {
    while (gpio_get(pin) != high)
        if (time_us_32() - start >= limit)
            return false;
    return true;
}
#endif
static const char *truth(bool ok) { return ok ? "true" : "false"; }
static void tdm(void) {
    unsigned frames = 0, errors = 0;
    const unsigned pins[] = {TX, RX, BCLK, FS};
    for (unsigned i = 0; i < 4; i++) {
        gpio_init(pins[i]);
        gpio_pull_down(pins[i]);
    }
    uint32_t irq;
#if PICO_RP2040
    // Wait with USB live and all pins inputs for the leader's long sync.
    if (!edge(FS, true, time_us_32(), 2000000))
        goto done;
    irq = save_and_disable_interrupts();
    uint32_t start = time_us_32();
    if (!edge(FS, false, start, 4000) || gpio_get(BCLK))
        goto release;
#else
    irq = save_and_disable_interrupts();
    uint32_t start = time_us_32();
    gpio_set_dir(BCLK, true);
    gpio_set_dir(FS, true);
    gpio_put(FS, true);
    busy_wait_us_32(2000);
    gpio_put(FS, false);
#endif
    gpio_set_dir(TX, true);
#if PICO_RP2350
    busy_wait_us_32(100);
#endif
    for (; frames < FRAMES; frames++) {
        uint32_t out = marker(TX, frames), in = 0;
        for (unsigned b = 0; b < 32; b++) {
            if (time_us_32() - start >= 100000)
                goto release;
            gpio_put(TX, out >> 31);
            out <<= 1;
#if PICO_RP2350
            gpio_put(FS, b == 0);
            busy_wait_us_32(7);
            gpio_put(BCLK, true);
            busy_wait_us_32(3);
#else
            if (!edge(BCLK, true, start, 100000))
                goto release;
            if (gpio_get(FS) != (b == 0))
                errors++;
#endif
            in = (in << 1) | gpio_get(RX);
#if PICO_RP2350
            busy_wait_us_32(4);
            gpio_put(BCLK, false);
#else
            if (!edge(BCLK, false, start, 100000))
                goto release;
#endif
        }
        if (in != marker(RX, frames))
            errors++;
    }
release:
    restore_interrupts(irq);
#if PICO_RP2040
done:
#endif
    for (unsigned i = 0; i < 4; i++) {
        gpio_set_dir(pins[i], false);
        gpio_disable_pulls(pins[i]);
        gpio_deinit(pins[i]);
    }
    printf("{\"ok\":%s,\"cmd\":\"tdm\",\"frames\":%u,\"errors\":%u}\n",
           truth(frames == FRAMES && !errors), frames, errors);
}
static void command(const char *s) {
    bool match = !strcmp(uid, EXPECT);
    if (!strcmp(s, "id")) {
        printf("{\"ok\":%s,\"cmd\":\"id\",\"board\":\"" BOARD
               "\",\"uid\":\"%s\",\"build\":\"H28\"}\n",
               truth(match), uid);
    } else if (!strcmp(s, "bootsel") || !strcmp(s, "reboot")) {
#if PICO_RP2350
        if (lit)
            panel(false);
#endif
        printf("{\"ok\":true,\"cmd\":\"%s\"}\n", s);
        sleep_ms(100);
        if (*s == 'b')
            reset_usb_boot(0, 0);
        watchdog_reboot(0, 0, 10);
        for (;;)
            tight_loop_contents();
    } else if (match && !strcmp(s, "tdm"))
        tdm();
#if PICO_RP2350
    else if (match && (!strcmp(s, "oled") || !strcmp(s, "off")))
        printf("{\"ok\":%s,\"cmd\":\"%s\"}\n", truth(panel(!strcmp(s, "oled"))), s);
#endif
    else
        puts("{\"ok\":false}");
}
int main(void) {
    watchdog_enable(4000, false);
    identify();
    stdio_usb_init();
    char line[16];
    unsigned n = 0;
    for (;;) {
        watchdog_update();
#if PICO_RP2350
        if (lit && time_us_32() - lit_at >= 10000000)
            panel(false);
#endif
        int c = getchar_timeout_us(1000);
        if (!stdio_usb_connected()) {
            n = 0;
            continue;
        }
        if (c < 0)
            continue;
        if (c == '\n') {
            if (n < sizeof line) {
                line[n] = 0;
                command(line);
            } else
                puts("{\"ok\":false}");
            n = 0;
        } else if (c < 'a' || c > 'z' || n >= sizeof line - 1)
            n = sizeof line;
        else
            line[n++] = c;
    }
}
