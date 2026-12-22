extern "C" int gpio_get_pad(unsigned);
// Alpha only. Every operation is requested independently. No start-up stimuli.
#include "pico/stdlib.h"
#include "tusb.h"
#include "pico/unique_id.h"
#include "pico/bootrom.h"
#include "hardware/watchdog.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"
#include "hardware/uart.h"

#include <cstdio>
#include <cstring>

static char uid[17];
static void reply(const char *text, bool usb = false) {
    if (usb) {
        tud_cdc_write_str(text);
        tud_cdc_write_char(10);
        tud_cdc_write_flush();
    } else {
        uart_puts(uart0, text);
        uart_putc_raw(uart0, '\n');
    }
}
#include "usb.hpp"
#include "visual.hpp"
#include "storage.hpp"
#include "sense.hpp"
#include "verify.hpp"
#include "shared/links.h"
static void quiet() {
    for (unsigned i = 18; i <= 21; ++i) {
        gpio_init(i);
        gpio_pull_down(i);
    }
}
static void command(char *s, bool usb) {
    char out[164];
    if (!usb && visual::state == visual::idle && !bus::active && net_cmd(uid, s, out, sizeof out)) {
        uart_puts(uart0, out);
        return;
    }
    net_stop();
    if (!strcmp(s, "id") || !strcmp(s, "INFO")) {
        snprintf(out, sizeof out,
                 "LINK 1.0 chip=RP2350B uid=%s via=%s tx=32 rx=33 ms=%lu build=R95g audio_oe=%d levels=%lu",
                 uid, usb ? "usb" : "uart", (unsigned long)to_ms_since_boot(get_absolute_time()),
                 int((sio_hw->gpio_oe >> 18) & 15), (unsigned long)((gpio_get_all() >> 18) & 7));
    } else if (!strncmp(s, "ping ", 5)) {
        snprintf(out, sizeof out, "pong %s %s %s", s + 5, uid, usb ? "usb" : "uart");
    } else if (!strcmp(s, "reboot") || !strcmp(s, "bootsel") || !strcmp(s, "BOOTSEL")) {
        visual::stop();
        quiet();
        snprintf(out, sizeof out, "OK %s %s", s, uid);
        reply(out, usb);
        sleep_ms(70);
        if (!strcmp(s, "reboot"))
            watchdog_reboot(0, 0, 10);
        else
            reset_usb_boot(0, 0);
        while (true)
            tight_loop_contents();
    } else if (bus::active)
        return bus::finish();
    else if (visual::state != visual::idle || !strcmp(s, "!")) {
        visual::stop();
        return;
    } else if (!usb && !strcmp(s, "OLED"))
        return visual::start(true);
    else if (!usb && !strcmp(s, "PIXEL"))
        return visual::start(false);
    else if (!usb && !strcmp(s, "HOST"))
        return bus::start();
    else if (!usb && !strcmp(s, "SD0"))
        verify::reset(out, sizeof out);
    else if (!usb && !strcmp(s, "INPUT"))
        verify::inputs(out, sizeof out);
    else if (!usb && !strcmp(s, "SD"))
        sd::check_card(out, sizeof out);
    else if (!usb && !strcmp(s, "SENSE"))
        return sense();
    else if (!usb && !strcmp(s, "PAD")) {
        quiet();
        for (unsigned j = 0; j <= 4; j++) {
            if (j == 1 || j == 2)
                gpio_pull_up(17 + j);
            sleep_ms(20);
            snprintf(out, sizeof out, "WEAK j=%u in=%lx oe=%lx raw=%d%d%d%d", j,
                     (unsigned long)(gpio_get_all() >> 18 & 15), (unsigned long)(sio_hw->gpio_oe >> 18 & 15),
                     gpio_get_pad(18), gpio_get_pad(19), gpio_get_pad(20), gpio_get_pad(21));
            reply(out);
            quiet();
        }
        strcpy(out, "END");
    } else {
        quiet();
        strcpy(out, "OK mute");
    }
    reply(out, usb);
}
struct Parser {
    char s[60]{};
    unsigned n = 0;
    bool bad = false;
    void feed(unsigned x, bool usb) {
        if (x == '\n') {
            s[n] = 0;
            if (n && !bad)
                command(s, usb);
            n = 0;
            bad = false;
        } else if (x != '\r') {
            if (x < 32 || x > 126 || n >= sizeof s - 1)
                bad = true;
            else
                s[n++] = char(x);
        }
    }
};
int main() {
    static_assert(!PICO_RP2350A);
    quiet();
    if (watchdog_enable_caused_reboot())
        reset_usb_boot(0, 0);
    watchdog_enable(2500, true);
    pico_get_unique_board_id_string(uid, sizeof uid);
    if (strcmp(uid, "A1257247063E2178"))
        reset_usb_boot(0, 0);
    set_sys_clock_khz(120000, true);
    uart_init(uart0, 115200);
    gpio_pull_up(33);
    gpio_set_function(32, GPIO_FUNC_UART);
    gpio_set_function(33, GPIO_FUNC_UART);
    tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    if (!tusb_init(0, &dev))
        reset_usb_boot(0, 0);
    Parser u, v;
    for (;;) {
        for (int i = 0; i < 32 && uart_is_readable(uart0); ++i)
            u.feed(uart_get_hw(uart0)->dr, false);
        tud_task_ext(0, false);
        bus::poll();
        if (tud_cdc_connected())
            for (int i = 0; i < 32; ++i) {
                int c = tud_cdc_read_char();
                if (c < 0)
                    break;
                v.feed(c, true);
            }
        else
            v = {};
        visual::poll();
        net_tick();
        watchdog_update();
        tight_loop_contents();
    }
}
