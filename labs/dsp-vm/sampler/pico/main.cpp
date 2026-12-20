// SRAM fixture. Optional digital USB only. No local audio, TDM or microphone setup.
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cstdlib>
#include <initializer_list>
#ifdef R12_USB
#include "usb.hpp"
#endif
#include "disk.hpp"

// Probe Hub reads the flash UID on SWD before loading this SRAM-only image.
extern "C" {
char uid[17] __attribute__((section(".uninitialized_data.r12")));
}
static FATFS fs;
static FIL file;
static char line[1024];
static bool mounted;
static uint8_t bytes[4096];
static void print(const char *fmt, ...) {
    char text[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(text, sizeof(text), fmt, ap);
    va_end(ap);
    uart_puts(uart0, text);
}
static bool allowed(const char *p) {
    return !strstr(p, "..") && !strchr(p, ':') && !strchr(p, '\\') && *p != '/';
}
#include "verify.hpp"
#ifdef R14
#include "../r14/palette.hpp"
#endif
#include "stream.hpp"
#include "layout.hpp"
#ifdef R12_USB
#include "live.hpp"
#endif
static void handle(char *c) {
#ifdef R12_USB
    if (!strcmp(c, "live")) {
        live::start();
        return;
    }
    if (live::enabled) {
        if (!strncmp(c, "budget ", 7))
            live::configure(strtoul(c + 7, nullptr, 10));
        else
            live::status();
        return;
    }
#endif
    if (!strcmp(c, "who")) {
        print("R12 A %s %u\n", uid, clock_get_hz(clk_sys));
    } else if (!strcmp(c, "card") && !mounted) {
        FRESULT error = f_mount(&fs, "", 1);
        mounted = error == FR_OK;
        print("mount=%u status=%u sectors=%u spi=%u fmt=%u cmd=%u cid=", error, card::status,
              card::sectors, card::speed, fs.fs_type, card::command);
        for (auto v : card::cid)
            print("%02x", v);
        print("\n");
    } else if (!strcmp(c, "stats")) {
        print("sectors=%u failures=%u worst=%u\n", card::reads, card::failures, card::worst);
    } else if (!mounted || !card::ready)
        print("ERR inactive\n");
#ifndef R14
    else if (!strncmp(c, "layout ", 7))
        layout(c + 7);
    else if (!strncmp(c, "breaks ", 7))
        layout(c + 7, true);
    else if (!strncmp(c, "crc ", 4)) {
        unsigned n, sum;
        if (fingerprint(c + 4, n, sum))
            print("crc %u %u\n", n, sum);
        else
            print("ERR crc\n");
    }
#endif
    else if (!strncmp(c, "ls ", 3) && allowed(c + 3)) {
        DIR dir;
        FILINFO info;
        auto err = f_opendir(&dir, c + 3);
        if (err == FR_OK) {
            for (int i = 0; i < 8192; ++i) {
                err = f_readdir(&dir, &info);
                if (err || !info.fname[0])
                    break;
                if (info.fname[0] == '.' || (info.fattrib & (AM_HID | AM_SYS)))
                    continue;
                print("%c %u %s\n", info.fattrib & AM_DIR ? 'D' : 'F', unsigned(info.fsize),
                      info.fname);
            }
            f_closedir(&dir);
        }
        print("end %u\n", err);
    }
#ifndef R14
    else if (!strncmp(c, "get ", 4)) {
        char *path;
        unsigned pos = strtoul(c + 4, &path, 10);
        unsigned len = strtoul(path, &path, 10);
        if (*path != ' ' || !allowed(++path) || !len || len > sizeof(bytes) ||
            f_open(&file, path, FA_READ)) {
            print("ERR open\n");
            return;
        }
        UINT n = 0;
        bool ok = pos <= f_size(&file) && len <= f_size(&file) - pos && !f_lseek(&file, pos) &&
                  !f_read(&file, bytes, len, &n) && n == len;
        f_close(&file);
        if (!ok)
            print("ERR range\n");
        else {
            print("data %u\n", n);
            uart_write_blocking(uart0, bytes, n);
        }
    }
#endif
    else
        trial::command(c);
}
int main() {
    // Core 1 stays halted during this SRAM test. Keep the 1 MHz timer running.
    timer_hw->dbgpause = 0;
    gpio_pull_up(yd::uart_rx);
    for (int pin : {26, 27}) {
        gpio_init(pin);
        gpio_pull_up(pin);
    }
    busy_wait_ms(5);
    auto first = gpio_get_all();
    busy_wait_ms(3);
    if (yd::identify(first, gpio_get_all()) || strcmp(uid, "5044187888936B1C"))
        return 1;
    uart_init(uart0, 115200);
    gpio_set_function(0, GPIO_FUNC_UART);
    gpio_set_function(1, GPIO_FUNC_UART);
    uart_set_translate_crlf(uart0, false);
    card::setupDma();
    hardware_alarm_claim(0);
    hardware_alarm_set_callback(0, trial::playBlock);
    unsigned n = 0;
    for (;;) {
#ifdef R12_USB
        live::work();
        if (!uart_is_readable(uart0))
            continue;
#endif
        char ch = uart_getc(uart0);
        if (ch == '\n') {
            line[n] = 0;
            handle(line);
            n = 0;
        } else if (ch != '\r' && n + 1 < sizeof(line))
            line[n++] = ch;
    }
}
