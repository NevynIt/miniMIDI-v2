// R109 panel exercise. Explicit identity + arm, digital counters only.
// No local I2S, card, downstream USB host, DAC or amplifier initialization.
#include "fixture.hpp"
#include "hardware/uart.h"
#if R109_PANEL
#include "hardware/structs/io_bank0.h"
#endif
#include "hardware/watchdog.h"
#include "ids.hpp"
#include "pico.hpp"
#include "pico/bootrom.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>
#if R120_USB
#include "pico/stdio_usb.h"
#endif
#if R120_ROLE == 0
#include "load.hpp"
static r120::fixture::Load load;
#elif R120_ROLE == 3
#include "service.h"
#endif

namespace {
using namespace r120;
constexpr auto Here = Role(R120_ROLE);
constexpr unsigned Tx = Here == Role::A ? 32 : 0, Rx = Tx + 1;
constexpr char Letter = "ABCD"[R120_ROLE];
constexpr auto Chip = Here == Role::A ? "RP2350B" : "RP2040";
static Bus<Here> bus;
static fixture::Station<Here> station;
static char uid[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
static bool ready = false;
static uint32_t take = 0, total = 0;
static void finish() {
    bus.stop();
#if R120_ROLE == 0
    load.end();
#endif
}

void send(bool usb, const char *fmt, ...) {
    char text[320];
    va_list args;
    va_start(args, fmt);
    vsnprintf(text, sizeof text, fmt, args);
    va_end(args);
    if (!usb)
        uart_puts(uart0, text);
#if R120_USB
    else
        stdio_put_string(text, strlen(text), false, false);
#endif
}

#if R109_PANEL
unsigned phase = Here == Role::A ? 4 : 3;
unsigned oe() {
    unsigned mask = 0;
    for (unsigned i = 2; i <= 22; ++i)
        if (io_bank0_hw->io[i].status & IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)
            mask |= 1u << i;
    return mask;
}
#endif
void stats(bool usb) {
    auto &s = bus.timing;
    send(usb,
         "R120 %c run=%lu state=%u blocks=%lu/%lu elapsed=%lu late=%lu flags=%lx rejects=%lu\n",
         Letter, take, unsigned(bus.state), s.blocks, total, s.lastUs - s.firstUs, s.late, s.flags,
         station.rejects);
    send(usb,
         "time service=%lu age=%lu copy=%lu poll=%lu backlog=%lu skew=%lu missed=%lu over750=%lu\n",
         s.maxService, s.maxAge, s.maxCopy, s.maxPoll, s.maxBacklog, s.maxSkew, s.misses,
         s.overTarget);
    for (unsigned i = 0; i < (Here == Role::D ? 1u : 3u); ++i) {
        const auto &l = station.report[i];
        send(usb, "lane %c gp=%u good=%lu bad=%lu first=%lu seen=%lu reason=%u digest=%08lx\n",
             "ABC"[i], pin(Role(i)), l.good, l.bad, l.firstBad, l.actual, unsigned(l.why),
             l.digest);
    }
#if R120_ROLE == 0
    send(usb, "load calls=%lu ok=%lu failures=%lu worst=%lu\n", load.calls, load.ok, load.failures,
         load.worst);
#endif
#if R109_PANEL
    send(usb, "panel phase=%u oe=%x\n", phase, oe());
#endif
    send(usb, "end %c\n", Letter);
}

bool number(const char *&s, uint32_t &out) {
    out = 0;
    if (*s < '0' || *s > '9')
        return false;
    do {
        unsigned d = *s++ - '0';
        if (out > (UINT32_MAX - d) / 10u)
            return false;
        out = out * 10u + d;
    } while (*s >= '0' && *s <= '9');
    return true;
}

void command(bool usb, const char *s) {
    if (!strcmp(s, "abort") || !strcmp(s, "panic")) {
        finish();
        return send(usb, "OK stopped %c\n", Letter);
    }
#if R120_ROLE == 3
    if (!strcmp(s, "update")) {
        finish();
        send(usb, "OK update\n");
        uart_tx_wait_blocking(uart0);
        mm_request_update();
    }
#else
    if (!strcmp(s, "bootsel")) {
        finish();
        send(usb, "OK bootsel %s\n", uid);
        sleep_ms(20);
        reset_usb_boot(0, 0);
    }
#endif
    if (!strcmp(s, "reboot")) {
        finish();
        send(usb, "OK reboot %s\n", uid);
        sleep_ms(20);
        watchdog_reboot(0, 0, 10);
        for (;;)
            tight_loop_contents();
    }
    // Never print or parse an arm while clocks are live.
    if (bus.running())
        return;
#if R109_PANEL
    if (!strcmp(s, "panel"))
        return send(usb, "panel phase=%u oe=%x\n", phase, oe());
    if (ready && !strncmp(s, "phase ", 6) && strlen(s) == 7 && bus.setCharliePhase(s[6] - '0')) {
        phase = s[6] - '0';
        return send(usb, "OK phase=%u\n", phase);
    }
#endif
    if (!strcmp(s, "id")) {
        return send(usb,
                    "LINK 1.0 chip=%s uid=%s via=%s tx=%u rx=%u ms=%lu "
#if R120_ROLE == 3
                    "mode=app build=R120 layout=" MM_LAYOUT " "
#endif
                    "fixture=R120 role=%c ready=%u\n",
                    Chip, uid, usb ? "usb" : "uart", Tx, Rx, to_ms_since_boot(get_absolute_time()),
                    Letter, unsigned(ready));
    }
    if (!strncmp(s, "ping ", 5))
        return send(usb, "pong %s %s %s\n", s + 5, uid, usb ? "usb" : "uart");
    if (!strcmp(s, "stats"))
        return stats(usb);
    if (!strncmp(s, "arm ", 4) && ready) {
        s += 4;
        uint32_t run, n;
        if (!number(s, run) || run <= take || *s != ' ' || !number(++s, n) || n < 16 ||
            n > MaxBlocks || (*s && (Here != Role::A || strcmp(s, " load") || n < 100)))
            return send(usb, "ERR arm\n");
        station.begin(run);
#if R120_ROLE == 0
        load = {};
        if (*s)
            load.begin(run);
#endif
        take = run;
        total = n;
        send(usb, "arming %c %lu %lu\n", Letter, take, total);
        if (!bus.arm(n, [](uint32_t k, Wire &tx) { station.prime(k, tx); })) {
            finish();
            send(usb, "ERR start\n");
        }
        return;
    }
    send(usb, "ERR command or identity\n");
}

struct Parser {
    char line[64]{};
    unsigned at = 0;
    bool bad = false;
    void byte(bool usb, int c) {
        if (c == '\r' || c == '\n') {
            if (!bad && at) {
                line[at] = 0;
                command(usb, line);
            }
            at = 0;
            bad = false;
        } else if (c < 32 || c > 126 || at + 1 >= sizeof line)
            bad = true;
        else
            line[at++] = char(c);
    }
};
} // namespace

int main() {
    set_sys_clock_khz(120000, true);
    pico_get_unique_board_id_string(uid, sizeof uid);
    uart_init(uart0, 115200);
    gpio_pull_up(Rx);
    gpio_set_function(Tx, GPIO_FUNC_UART);
    gpio_set_function(Rx, GPIO_FUNC_UART);
    watchdog_enable(2500, true);
#if R120_ROLE == 3
    if (strcmp(uid, ids[R120_ROLE]) || !mm_confirm_boot())
        mm_request_update();
#endif
#if R120_USB
    stdio_usb_init();
    Parser usb;
#endif
    Parser serial;
#if R109_PANEL
    ready = !strcmp(uid, ids[R120_ROLE]) && bus.init(true);
#else
    ready = !strcmp(uid, ids[R120_ROLE]) && bus.init();
#endif
    for (;;) {
        watchdog_update();
        if (bus.running()) {
            bus.poll([](uint32_t k, const Wire *a, const Wire *b, const Wire *c, Wire *tx) {
                station.step(k, a, b, c, tx);
            });
#if R120_ROLE == 0
            if (bus.running())
                load.poll(bus.timing.blocks, total);
            else
                load.end();
#endif
        }
        if (uart_is_readable(uart0))
            serial.byte(false, uart_getc(uart0));
#if R120_USB
        if (!stdio_usb_connected())
            usb = {};
        else {
            int c = stdio_getchar_timeout_us(0);
            if (c >= 0)
                usb.byte(true, c);
        }
#endif
    }
}
