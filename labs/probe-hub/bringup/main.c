// Wired R9 commissioning. One console per transport. No application peripheral setup.
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "pico/unique_id.h"
#include "pico/bootrom.h"
#include "hardware/uart.h"
#include "hardware/watchdog.h"
#include <stdio.h>
#include <string.h>
#ifdef MM_LINK_CHECK
#include "links.h"
#endif

#if defined(MM_RESIDENT) || defined(MM_APP)
#include "update/service.h"
#endif
#ifdef MM_RESIDENT
#define SUFFIX " mode=loader layout=" MM_LAYOUT
#elif defined(MM_APP)
#define SUFFIX " mode=app build=" MM_APP " layout=" MM_LAYOUT
#elif defined(MM_LINK_CHECK)
#define SUFFIX " build=R95net"
#else
#define SUFFIX ""
#endif

#if PICO_RP2040
#define CHIP "RP2040"
enum { TX = 0, RX = 1 };
#elif PICO_RP2350 && !PICO_RP2350A
#define CHIP "RP2350B"
enum { TX = 32, RX = 33 };
#else
#error "Unsupported target"
#endif

typedef struct {
    char line[48];
    unsigned used;
    bool bad;
} Parser;

// The ELF symbol lets the operator check the same live board over SWD without halting it.
volatile struct {
    uint32_t magic, uptime_ms, uart_commands, usb_commands;
    char uid[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
} link_status;
static char uid[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];

static void command(char *s, bool usb) {
    char reply[144];
#ifdef MM_LINK_CHECK
    if (!usb && net_cmd(uid, s, reply, sizeof reply)) {
        uart_write_blocking(uart0, (const uint8_t *)reply, strlen(reply));
        return;
    }
    net_stop();
#endif
    const char *path = usb ? "usb" : "uart";
    if (usb)
        link_status.usb_commands++;
    else
        link_status.uart_commands++;
    bool rom = !strcmp(s, "bootsel") || !strcmp(s, "BOOTSEL");
    bool reboot = !strcmp(s, "reboot") || !strcmp(s, "REBOOT");
#if defined(MM_RESIDENT) || defined(MM_APP)
    if (!strcmp(s, "update")) {
        bool resident = false;
#ifdef MM_RESIDENT
        resident = true;
#endif
        const char *ack = resident ? "OK loader\n" : "OK update\n";
        if (usb)
            stdio_put_string(ack, strlen(ack), false, false);
        else
            uart_write_blocking(uart0, (const uint8_t *)ack, strlen(ack));
        if (!resident) {
            if (!usb)
                uart_tx_wait_blocking(uart0);
            sleep_ms(50);
            mm_request_update();
        }
        return;
    }
#endif
#ifdef MM_RESIDENT
    if (!usb && !strcmp(s, "upload")) {
        mm_transfer(uid);
        return;
    }
#endif
    if (!strcmp(s, "id") || !strcmp(s, "?") || !strcmp(s, "ID"))
        snprintf(reply, sizeof reply, "LINK 1.0 chip=%s uid=%s via=%s tx=%u rx=%u ms=%lu" SUFFIX "\n",
                 CHIP, uid, path, TX, RX, (unsigned long)link_status.uptime_ms);
    else if (!strncmp(s, "ping ", 5) && s[5])
        snprintf(reply, sizeof reply, "pong %s %s %s\n", s + 5, uid, path);
    else if (rom || reboot)
        snprintf(reply, sizeof reply, "OK %s %s\n", rom ? "bootsel" : "reboot", uid);
    else
        strcpy(reply, "id | ping <text> | reboot | bootsel\n");
    if (usb)
        stdio_put_string(reply, strlen(reply), false, false);
    else
        uart_write_blocking(uart0, (const uint8_t *)reply, strlen(reply));
    if (rom || reboot) {
        if (!usb)
            uart_tx_wait_blocking(uart0);
        sleep_ms(60);
        if (rom)
            reset_usb_boot(0, 0);
        watchdog_reboot(0, 0, 10);
        for (;;)
            tight_loop_contents();
    }
}

static void feed(Parser *p, int c, bool usb) {
    if (c == '\n' || c == '\r') {
        if (p->used && !p->bad) {
            p->line[p->used] = 0;
            command(p->line, usb);
        }
        *p = (Parser){0};
    } else if (c < 32 || c > 126 || p->used >= sizeof p->line - 1) {
        p->bad = true;
    } else {
        p->line[p->used++] = (char)c;
    }
}

int main(void) {
#ifdef MM_RESIDENT
    bool forced = watchdog_enable_caused_reboot() || watchdog_hw->scratch[2] == MM_ENTER;
    watchdog_hw->scratch[2] = 0;
#elif !defined(MM_APP)
    if (watchdog_enable_caused_reboot())
        reset_usb_boot(0, 0);
#endif
    watchdog_enable(2500, true);
    pico_get_unique_board_id_string(uid, sizeof uid);
    memcpy((void *)link_status.uid, uid, sizeof uid);
    gpio_pull_up(RX);
    uart_init(uart0, 115200);
    uart_set_format(uart0, 8, 1, UART_PARITY_NONE);
    gpio_set_function(RX, GPIO_FUNC_UART);
    gpio_set_function(TX, GPIO_FUNC_UART);
#ifdef MM_RESIDENT
    mm_boot(uid, forced);
#endif
#ifdef MM_APP
    if (!mm_confirm_boot())
        mm_request_update();
#endif
    stdio_usb_init();
    Parser u = {0}, v = {0};
    link_status.magic = 0x4c494e4b;
    for (;;) {
        link_status.uptime_ms = to_ms_since_boot(get_absolute_time());
        for (int i = 0; i < 32 && uart_is_readable(uart0); ++i) {
            const unsigned data = uart_get_hw(uart0)->dr;
            if (data & 0xf00u)
                u.bad = true;
            feed(&u, data & 255, false);
        }
        if (!stdio_usb_connected())
            v = (Parser){0};
        else
            for (int i = 0; i < 32; ++i) {
                int c = stdio_getchar_timeout_us(0);
                if (c < 0)
                    break;
                feed(&v, c, true);
            }
#ifdef MM_LINK_CHECK
        net_tick();
#endif
        watchdog_update();
        tight_loop_contents();
    }
}
