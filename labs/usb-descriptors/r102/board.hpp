#pragma once
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/unique_id.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "hardware/uart.h"
#include "tusb.h"
#include <cstdio>
#include <cstring>
#include <cstdarg>
#include "ids.hpp"
#include "phrase.hpp"

static char uid[17];
static unsigned outputs(unsigned pin) {
    unsigned v = 0;
    for (unsigned n = 0; n < 4; ++n)
        v |= ((io_bank0_hw->io[pin + n].status >> IO_BANK0_GPIO0_STATUS_OETOPAD_LSB) & 1u) << n;
    return v;
}
[[noreturn]] static void reboot() {
    watchdog_reboot(0, 0, 10);
    for (;;)
        tight_loop_contents();
}
static void setup(unsigned tx, const char *expected) {
    watchdog_enable(2500, true);
    pico_get_unique_board_id_string(uid, sizeof uid);
    if (strcmp(uid, expected) || outputs(18) || outputs(10))
        reboot();
    uart_init(uart0, 115200);
    gpio_pull_up(tx + 1);
    gpio_set_function(tx, GPIO_FUNC_UART);
    gpio_set_function(tx + 1, GPIO_FUNC_UART);
}
// Replies are bounded. On Alpha, use native CDC for measurement to avoid
// spending multiple USB frames waiting for UART shift-out. P2 is recovery.
static bool usb;
static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...) {
    char out[508];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(out, sizeof out, fmt, ap);
    va_end(ap);
    if (n < 0 || unsigned(n) >= sizeof out)
        strcpy(out, "ERR size");
#ifdef DESK_A
    if (usb) {
        tud_cdc_write_str(out);
        tud_cdc_write_char(10);
        tud_cdc_write_flush();
        return;
    }
#endif
    uart_puts(uart0, out);
    uart_putc_raw(uart0, '\n');
}
// Exact unsigned command parameters. No scanf, signs, suffixes or wrap.
static bool numbers(const char *s, const char *op, unsigned &x, unsigned *y = nullptr) {
    auto len = strlen(op);
    if (strncmp(s, op, len) || s[len] != ' ')
        return false;
    s += len + 1;
    auto read = [&](unsigned &v) {
        v = 0;
        if (*s < '0' || *s > '9')
            return false;
        while (*s >= '0' && *s <= '9') {
            v = v * 10 + unsigned(*s++ - '0');
            if (v > 65535)
                return false;
        }
        return true;
    };
    return read(x) && (!y || (*s++ == ' ' && read(*y))) && !*s;
}
static void command(const char *);
struct Line {
    char s[60]{};
    unsigned n{};
    bool bad{};
    void feed(unsigned c, bool port) {
        if (c == 10) {
            usb = port;
            if (n && !bad) {
                s[n] = 0;
                if (!strcmp(s, "REBOOT") || !strcmp(s, "reboot"))
                    reboot();
                else
                    command(s);
            }
            n = 0;
            bad = false;
        } else if (c == 13)
            return;
        else if (n + 1 >= sizeof s || c < 32 || c > 126)
            bad = true;
        else
            s[n++] = char(c);
    }
};
static void console() {
    static Line p;
    for (unsigned i = 0; i < 24 && uart_is_readable(uart0); ++i)
        p.feed(uart_get_hw(uart0)->dr, false);
#ifdef DESK_A
    static Line q;
    for (unsigned i = 0; i < 24 && tud_cdc_connected() && tud_cdc_available(); ++i)
        q.feed(tud_cdc_read_char(), true);
#endif
}
