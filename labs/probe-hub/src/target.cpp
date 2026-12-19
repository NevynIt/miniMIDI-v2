// Fixture for an ordinary RP2040 target. No target USB endpoint required.
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "hardware/structs/watchdog.h"
#include "hardware/structs/vreg_and_chip_reset.h"
#include "hardware/uart.h"
#include <string.h>
#ifdef HUB_YD
#include "yd_bench.hpp"
#include "yd_console.hpp"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include <stdio.h>
#ifdef HUB_PANEL
#include "panel.hpp"
#ifdef HUB_WORKBENCH
#include "apc.hpp"
#endif
#endif

static uint8_t read_straps() {
    for (unsigned pin = yd::id0; pin <= yd::id1; ++pin) {
        gpio_init(pin);
        gpio_pull_up(pin);
    }
    busy_wait_us_32(500);
    uint32_t first = gpio_get_all();
    busy_wait_us_32(500);
    return yd::identify(first, gpio_get_all());
}
#endif

struct State {
    uint32_t magic, boots, heartbeat, rx, tx, last, errors, reason;
    uint8_t uid[8];
    char build[48];
};
extern "C" {
volatile State __scratch_x("witness") witness;
__attribute__((noinline)) void tick() { ++witness.heartbeat; }
}
uint16_t crc(const uint8_t *buf, unsigned n) {
    uint16_t x = 0xffff;
    while (n--) {
        x ^= *buf++ << 8;
        for (unsigned k = 0; k < 8; ++k)
            x = x & 0x8000 ? (x << 1) ^ 0x1021 : x << 1;
    }
    return x;
}
#ifdef HUB_YD
static void answer(yd::Command cmd, const char *identity, const char *request, char role) {
    const char *text;
    switch (cmd) {
    case yd::Command::identity: text = identity; break;
    case yd::Command::help: text = "YD id | reboot | bootsel\n"; break;
    case yd::Command::reboot: text = "OK reboot\n"; break;
    case yd::Command::bootsel: text = "OK bootsel\n"; break;
#ifdef HUB_PANEL
    case yd::Command::panel:
        if (role != 'B')
            return;
        text = panel::run(request);
        break;
#endif
#ifdef HUB_WORKBENCH
    case yd::Command::apc:
        if (role != 'C' || !usb::running)
            return;
        text = usb::run(request);
        break;
#endif
    default: return;
    }
    const size_t size = strlen(text);
    uart_write_blocking(uart0, reinterpret_cast<const uint8_t *>(text), size);
    witness.tx += size;
    if (cmd == yd::Command::reboot || cmd == yd::Command::bootsel) {
#ifdef HUB_PANEL
        if (role == 'B')
            panel::clear();
#endif
#ifdef HUB_WORKBENCH
        if (usb::running && usb::current >= 0)
            usb::run("padOff");
#endif
        // The entire acknowledgement must leave GP0 before the UART resets.
        uart_tx_wait_blocking(uart0);
        if (cmd == yd::Command::bootsel)
            rom_reset_usb_boot(0, 0);
        watchdog_reboot(0, 0, 10);
        while (true)
            tight_loop_contents();
    }
}
#endif
int main() {
    pico_unique_board_id_t id;
    pico_get_unique_board_id(&id);
    State init{};
    init.boots = ++watchdog_hw->scratch[2];
    init.reason = vreg_and_chip_reset_hw->chip_reset;
    memcpy(init.uid, id.id, 8);
#ifdef HUB_YD
    // Sample once before any role-specific output.
    const uint8_t code = read_straps();
    const auto &role = yd::roles[code];
#ifdef HUB_WORKBENCH
    snprintf(init.build, sizeof init.build, "web-%c-%s", role.name, HUB_REV);
#elif defined(HUB_PANEL)
    snprintf(init.build, sizeof init.build, "panel-%c-%s", role.name, HUB_REV);
#else
    snprintf(init.build, sizeof init.build, "yd-%c-%s", role.name, HUB_REV);
#endif
    char uid[PICO_UNIQUE_BOARD_ID_SIZE_BYTES * 2 + 1], reply[80];
    pico_get_unique_board_id_string(uid, sizeof uid);
    snprintf(reply, sizeof reply, "YD role=%c id=%u uid=%s\n", role.name, unsigned(code), uid);
    yd::Console console;
    char allowed = role.name;
#ifdef HUB_WORKBENCH
    // A changed strap must not enable an unexpected USB host or panel.
    if ((allowed == 'C' && strcmp(uid, "5044187858B16B0C")) ||
        (allowed == 'B' && strcmp(uid, "50447350C057631C")))
        allowed = '-';
#endif
#else
    strcpy(init.build, "target-" HUB_REV);
#endif
    memcpy((void *)&witness, &init, sizeof init);
    uart_init(uart0, 115200);
#ifdef HUB_YD
    gpio_pull_up(yd::uart_rx); // Idle high until this slot's bridge is enabled.
    gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
    gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
#else
    gpio_set_function(0, GPIO_FUNC_UART);
    gpio_set_function(1, GPIO_FUNC_UART);
#endif
    uart_set_fifo_enabled(uart0, true);
    witness.magic = 0x48554231;
    uint8_t frame[32];
    unsigned n = 0;
#ifdef HUB_WORKBENCH
    if (allowed == 'C') {
        tusb_rhport_init_t init_host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
        usb::running = tusb_init(0, &init_host);
    }
#endif
    for (;;) {
        tick();
#ifdef HUB_WORKBENCH
        usb::service();
#endif
#ifdef HUB_PANEL
        if (allowed == 'B')
            panel::poll();
#endif
        if (!uart_is_readable(uart0))
            continue;
        uint8_t ch = uart_getc(uart0);
        ++witness.rx;
#ifdef HUB_YD
        // The first byte clears any partial command. Keep frame payloads opaque.
        if (!n) {
            auto command = console.push(ch);
            answer(command, reply, console.request(), allowed);
        }
#endif
        if (!n && ch != 0xa5)
            continue;
        frame[n++] = ch;
        if (n < sizeof frame)
            continue;
        n = 0;
        if (crc(frame, 30) != (frame[30] | frame[31] << 8)) {
            ++witness.errors;
            continue;
        }
        uint32_t seq;
        memcpy(&seq, frame + 2, 4);
        witness.last = seq;
        frame[0] = 0x5a;
        memcpy(frame + 6, id.id, 8);
        uint16_t sum = crc(frame, 30);
        memcpy(frame + 30, &sum, 2);
        uart_write_blocking(uart0, frame, sizeof frame);
        witness.tx += sizeof frame;
    }
}
