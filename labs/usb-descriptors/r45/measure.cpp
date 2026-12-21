// Fixed, volatile capture instrument for YD C. No output device, GPIO audio,
// microphone, filesystems, general-purpose MIDI or command passthrough.
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "hardware/structs/timer.h"
#include "yd_bench.hpp"
#include "tusb.h"
#include "../r19/score.hpp"
#include "expected.hpp"
#include <cstdio>
#include <cstring>
#include <initializer_list>

// Adapt R19's Studio descriptor, CDC and IN paths. R20 provided the
// mk2 cable map and the explicit colour-zero clearing convention.
#include "meter.hpp"
#include "hardware/structs/io_bank0.h"
using namespace r45;
static_assert(sizeof(expected_config) == 439);
extern "C" {
char __uninitialized_ram(r45_uid)[17];
int key_poll(uint8_t addr, uint8_t* data, uint32_t* arrival);
int audio_sof();
int studio_in(uint8_t addr, uint8_t* buf, uint32_t end);
}

namespace {
uint8_t studio, apc;
bool changed, verified, transfer, ok;
uint32_t count, devices, configs;
uint8_t parent[10], port[10];
char serial[32];

void line(const char* s) {
    uart_puts(uart0, s);
    uart_putc_raw(uart0, '\n');
}
void pump() {
    tuh_task_ext(0, false);
}
bool peers() {
    return studio && apc && !changed && tuh_mounted(studio) && tuh_mounted(apc);
}
void complete(tuh_xfer_t* x) {
    transfer = false;
    ok = x->result == XFER_RESULT_SUCCESS;
    count = x->actual_len;
}
// Literal destination endpoints. USB audio playback and storage stay closed.
bool bulk(uint8_t endpoint, void* data, unsigned size) {
    uint8_t dest = endpoint == 1 ? apc : studio;
    if (!verified || !dest || changed || !tuh_mounted(dest))
        return false;
    tuh_xfer_t x{};
    x.daddr = dest;
    x.ep_addr = endpoint;
    x.buflen = size;
    x.buffer = static_cast<uint8_t*>(data);
    x.complete_cb = complete;
    ok = false;
    transfer = tuh_edpt_xfer(&x);
    uint32_t start = time_us_32();
    while (transfer && time_us_32() - start < 20000)
        pump();
    if (transfer) {
        tuh_edpt_abort_xfer(dest, endpoint);
        transfer = false;
        return false;
    }
    return ok && (endpoint == 0x84 ? count <= size : count == size);
}
enum Command { Status, Quiet, Dry, Restore };
bool console(Command cmdType) {
    // Only temporary Synth A send changes. No project loads or saves.
    char cmd[18];
    strcpy(cmd, cmdType == Status  ? "@status\n"
                : cmdType == Quiet ? "@quiet\n"
                : cmdType == Dry   ? "@audio 2 3\n"
                                   : "@audio 2 7\n");
    if (!bulk(4, cmd, strlen(cmd)))
        return false;
    char text[1856]{};
    unsigned used = 0;
    while (used + 64 < sizeof text && bulk(0x84, text + used, 64)) {
        used += count;
        auto start = strchr(text, 0x1e);
        auto end = start ? strchr(start, '\n') : nullptr;
        if (end) {
            *end = 0;
            if (cmdType != Status)
                return !strcmp(start + 1, "OK");
            line(start + 1);
            return true;
        }
        if (!count)
            break;
    }
    return false;
}
bool text(uint8_t id, char* s) {
    uint8_t b[64]{};
    if (tuh_descriptor_get_string_sync(studio, id, 0x409, b, sizeof b) != XFER_RESULT_SUCCESS || b[1] != 3 ||
        b[0] < 4 || b[0] > sizeof b || b[0] % 2)
        return false;
    for (unsigned i = 2; i < b[0]; i += 2) {
        if (b[i + 1] || b[i] < 32 || b[i] > 126)
            return false;
        *s++ = b[i];
    }
    *s = 0;
    return true;
}
bool identify() {
    char product[32], a[32], b[32];
    if (!peers() || !text(2, product) || strcmp(product, "miniMIDI Studio") || !text(3, serial) ||
        strcmp(serial, "5044466888A8CC1C") || parent[studio] != 8 || port[studio] != 4 || parent[apc] != 7 ||
        port[apc] != 4 || !text(9, a) || !text(10, b) || strcmp(a, "Prism") || strcmp(b, "Reed"))
        return false;
    // UAC2 Clock Source 1 on AC interface 0, GET_CUR frequency.
    uint32_t hz = 0;
    tusb_control_request_t req{};
    req.bmRequestType = 0xa1;
    req.bRequest = 1;
    req.wIndex = req.wValue = 0x100;
    req.wLength = 4;
    tuh_xfer_t x{};
    x.daddr = studio;
    x.setup = &req;
    x.buffer = reinterpret_cast<uint8_t*>(&hz);
    if (!tuh_control_xfer(&x) || x.result != XFER_RESULT_SUCCESS || x.actual_len != 4 || hz != 48000)
        return false;
    for (uint8_t ep : {0x05, 0x04, 0x84}) {
        tusb_desc_endpoint_t endpoint{};
        endpoint.bLength = 7;
        endpoint.bDescriptorType = 5;
        endpoint.bEndpointAddress = ep;
        endpoint.bmAttributes.xfer = TUSB_XFER_BULK;
        endpoint.wMaxPacketSize = 64;
        if (!tuh_edpt_open(studio, &endpoint))
            return false;
    }
    tusb_desc_endpoint_t panel{};
    panel.bLength = 7;
    panel.bDescriptorType = 5;
    panel.bEndpointAddress = 1;
    panel.bmAttributes.xfer = TUSB_XFER_BULK;
    panel.wMaxPacketSize = 32;
    if (!tuh_edpt_open(apc, &panel))
        return false;
    char info[192];
    snprintf(info, sizeof info, "R45 C %s %luHz %s %s %u.%u/%u %s %s %luHz APC %u.%u/%u", r45_uid,
             clock_get_hz(clk_sys), product, serial, parent[studio], port[studio], studio, a, b, hz,
             parent[apc], port[apc], apc);
    line(info);
    return true;
}
bool alternate(uint8_t setting) {
    xfer_result_t result = XFER_RESULT_FAILED;
    return verified && !changed && tuh_mounted(studio) &&
           tuh_interface_set(studio, 1, setting, nullptr, uintptr_t(&result)) &&
           result == XFER_RESULT_SUCCESS;
}
#include "take.inc"
void report() {
    char s[192];
    for (unsigned j = 0; j < 2; j++) {
        const auto& p = meter.phase[j];
        snprintf(s, sizeof s, "M %u %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu", j, p.sofs, p.missed,
                 p.duplicates, p.shorts, p.wide, p.pcm, p.frames, p.active, p.nonzero, p.ledTx, p.ledMessages,
                 p.largestGap);
        line(s);
    }
    for (unsigned i = 0; i < meter.used; i++) {
        const auto& e = meter.ev[i];
        snprintf(s, sizeof s, "E %u %lu %u %u %u %u %lu %lu %lu %lu %lu %lu %lu %lu %lu %lu", i, e.phase,
                 e.msg.cin, e.msg.status, e.msg.key, e.msg.value, e.rx - start, e.submit - start,
                 e.ack - start, e.onset == none ? none : e.onset - start, e.packet, e.frame, e.gaps, e.flags,
                 e.quiet, e.mate);
        line(s);
        watchdog_update();
        pump();
    }
    line("DONE");
}
} // namespace

extern "C" {
void tuh_enum_descriptor_device_cb(uint8_t addr, const tusb_desc_device_t* d) {
    if (addr >= 10 || verified) {
        changed = true;
        return;
    }
    devices |= 1u << addr;
    tuh_bus_info_t bus{};
    tuh_bus_info_get(addr, &bus);
    parent[addr] = bus.hub_addr;
    port[addr] = bus.hub_port;
    if (d->idVendor == 0x09e8)
        busy_wait_ms(50);
}
bool tuh_enum_descriptor_configuration_cb(uint8_t addr, uint8_t, const tusb_desc_configuration_t* cfg) {
    if (addr >= 10 || verified)
        return false;
    configs |= 1u << addr;
    tusb_desc_device_t d{};
    if (!tuh_descriptor_get_device_local(addr, &d))
        return false;
    if (d.idVendor == 0x0bda && d.idProduct == 0x5411)
        return true;
    if (d.idVendor == 0x09e8 && d.idProduct == 0x004e && cfg->wTotalLength == 145 && !apc) {
        constexpr uint8_t tail[] = {9, 5, 0x81, 2, 32, 0, 0, 0, 0, 8, 0x25, 1, 2, 0x21, 0x23, 0, 0};
        constexpr uint8_t out[] = {9, 5, 1, 2, 32, 0};
        auto raw = reinterpret_cast<const uint8_t*>(cfg);
        if (memcmp(raw + 145 - sizeof tail, tail, sizeof tail) ||
            memcmp(raw + 145 - 2 * sizeof tail, out, sizeof out) || raw[8] != 250)
            return false;
        busy_wait_ms(25);
        apc = addr;
        return true;
    }
    if (!studio && sizeof d == sizeof expected_device && !memcmp(&d, expected_device, sizeof d) &&
        cfg->wTotalLength == sizeof expected_config &&
        !memcmp(cfg, expected_config, sizeof expected_config)) {
        studio = addr;
        return true;
    }
    changed = true;
    return false;
}
void tuh_umount_cb(uint8_t) {
    changed = true;
}
}

int main() {
    timer_hw->dbgpause = 0;
    for (unsigned pin = yd::id0; pin <= yd::id1; pin++) {
        gpio_init(pin);
        gpio_pull_up(pin);
    }
    busy_wait_us_32(500);
    auto first = gpio_get_all();
    busy_wait_us_32(500);
    if (yd::identify(first, gpio_get_all()) != 1 || memcmp(r45_uid, "5044187858B16B0C", 17)) {
        watchdog_reboot(0, 0, 20);
        for (;;)
            tight_loop_contents();
    }
    gpio_pull_up(yd::uart_rx);
    gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
    uart_init(uart0, 115200);
    gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
    watchdog_enable(3500, false);
    tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
    busy_wait_ms(100);
    if (tusb_init(0, &host)) {
        auto boot = time_us_64();
        while (time_us_64() - boot < 480000000) {
            watchdog_update();
            pump();
            if (!uart_is_readable(uart0))
                continue;
            int c = uart_getc(uart0);
            if (c == 'X')
                break;
            if (c == '?' && !verified) {
                if (!(verified = identify())) {
                    char detail[90];
                    snprintf(detail, sizeof detail, "NO MATCH studio=%d apc=%d change=%d addr=%lu cfg=%lu",
                             studio, apc, changed, devices, configs);
                    line(detail);
                }
            } else if (c == 'S' && verified) {
                if (!console(Status))
                    line("STATUS ERROR");
            } else if (verified && (c == 'A' || c == 'B' || c == 'L'))
                take(c);
            else if (c == 'T')
                report();
            else if (c == '!') {
                line(cleanup() ? "IDLE" : "CLOSE FAILED");
            }
        }
        cleanup();
    }
    watchdog_reboot(0, 0, 20);
    for (;;)
        tight_loop_contents();
}
