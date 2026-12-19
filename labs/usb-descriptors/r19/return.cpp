// Fixed, volatile capture instrument for YD C. No output device, GPIO audio,
// microphone, filesystems, general-purpose MIDI or command passthrough.
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "hardware/structs/timer.h"
#include "yd_bench.hpp"
#include "tusb.h"
#include "score.hpp"
#include "expected.hpp"
#include <cstdio>
#include <cstring>
#include <initializer_list>

struct Row {
    uint32_t sof_us;
    uint16_t sof;
    int16_t bytes;
    uint16_t start_us, done_us, submit_us, ack_us, peer_us, flags;
    uint8_t pcm[196];
};
static_assert(sizeof(Row) == 216 && sizeof(expected_config) == 439);
extern "C" {
char __uninitialized_ram(r19_uid)[17];
Row capture[phrase::length];
int audio_sof();
int studio_in(uint8_t addr, uint8_t* buf, uint32_t end);
}

namespace {
uint8_t studio, apc;
bool changed, verified, transfer, ok;
uint32_t count;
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
// Only EP05 MIDI and the two status console endpoints are opened.
bool bulk(uint8_t endpoint, void* data, unsigned size) {
    if (!verified || !studio || changed || !tuh_mounted(studio))
        return false;
    tuh_xfer_t x{};
    x.daddr = studio;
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
        tuh_edpt_abort_xfer(studio, endpoint);
        transfer = false;
        return false;
    }
    return ok && (endpoint == 0x84 ? count <= size : count == size);
}
bool console(bool quiet) {
    // Literal commands only. Do not select or load a project.
    char cmd[10];
    strcpy(cmd, quiet ? "@quiet\n" : "@status\n");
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
            if (quiet)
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
        strlen(serial) != 16 || !strcmp(serial, "E6625887D3712437") || !text(9, a) || !text(10, b) ||
        strcmp(a, "Prism") || strcmp(b, "Reed"))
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
    char info[192];
    snprintf(info, sizeof info, "R19 C %s %luHz %s %s %u.%u/%u %s %s %luHz APC %u.%u/%u", r19_uid,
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
bool peerRead() {
    // One control transfer to a different device. No LEDs or gesture traffic.
    tusb_desc_device_t d{};
    return tuh_descriptor_get_device_sync(apc, &d, sizeof d) == XFER_RESULT_SUCCESS && d.bLength == 18 &&
           d.idVendor == 0x09e8 && d.idProduct == 0x004e;
}
void take(bool loaded) {
    if (!verified || !peers() || !alternate(1))
        return line("ALT ERROR");
    memset(capture, 0, sizeof capture);
    unsigned rows = 0, events = 0, traffic = 0, duplicates = 0;
    int prev = -1;
    // Bound the loop even if SOF stops. Consume any pending frame before
    // starting. First 64 ms include priming and serve as the quiet baseline.
    audio_sof();
    uint32_t t0 = time_us_32();
    while (rows < phrase::length && time_us_32() - t0 < 1100000 && peers() && !uart_is_readable(uart0)) {
        pump();
        int n = audio_sof();
        if (n < 0)
            continue;
        if (n == prev) {
            duplicates++;
            continue;
        }
        auto& r = capture[rows++];
        uint32_t t = time_us_32();
        r.sof_us = t;
        r.sof = n;
        prev = n;
        if (events < 8 && rows - 1 == phrase::due(events)) {
            auto msg = phrase::event(events);
            r.submit_us = time_us_32() - t;
            if (!bulk(5, &msg, sizeof msg))
                break;
            r.ack_us = time_us_32() - t;
            r.flags |= 1;
            events++;
        }
        while (time_us_32() - t < 220)
            tight_loop_contents();
        r.start_us = time_us_32() - t;
        r.bytes = studio_in(studio, r.pcm, t + 800);
        r.done_us = time_us_32() - t;
        if (loaded && (rows & 1)) {
            if (!peerRead())
                break;
            r.peer_us = time_us_32() - t;
            r.flags |= 2;
            traffic++;
        }
    }
    bool closed = alternate(0);
    // Explicit recovery even if the transfer loop stopped mid-note.
    bool muted = console(true);
    char info[160];
    snprintf(info, sizeof info, "END %u %u %u %u %u %u %lu", rows, events, traffic, duplicates, closed, muted,
             time_us_32() - t0);
    line(info);
}
} // namespace

extern "C" {
void tuh_enum_descriptor_device_cb(uint8_t addr, const tusb_desc_device_t* d) {
    if (addr >= 10 || verified) {
        changed = true;
        return;
    }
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
    tusb_desc_device_t d{};
    if (!tuh_descriptor_get_device_local(addr, &d))
        return false;
    if (d.idVendor == 0x0bda && d.idProduct == 0x5411)
        return true;
    if (d.idVendor == 0x09e8 && d.idProduct == 0x004e && cfg->wTotalLength == 145 && !apc) {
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
    if (yd::identify(first, gpio_get_all()) != 1 || memcmp(r19_uid, "5044187858B16B0C", 17)) {
        watchdog_reboot(0, 0, 20);
        for (;;)
            tight_loop_contents();
    }
    uart_init(uart0, 115200);
    gpio_pull_up(yd::uart_rx);
    gpio_set_function(yd::uart_tx, GPIO_FUNC_UART);
    gpio_set_function(yd::uart_rx, GPIO_FUNC_UART);
    watchdog_enable(3500, false);
    tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
    busy_wait_ms(100);
    if (tusb_init(0, &host)) {
        auto boot = time_us_64();
        while (time_us_64() - boot < 35000000) {
            watchdog_update();
            pump();
            if (!uart_is_readable(uart0))
                continue;
            int c = uart_getc(uart0);
            if (c == 'X')
                break;
            if (c == '?' && !verified) {
                if (!(verified = identify())) {
                    char detail[80];
                    snprintf(detail, sizeof detail, "NO MATCH studio=%d apc=%d change=%d", studio, apc,
                             changed);
                    line(detail);
                }
            } else if (c == 'S' && verified) {
                if (!console(false))
                    line("STATUS ERROR");
            } else if (c == 'A' || c == 'B')
                take(c == 'B');
        }
    }
    // Clear the private PCM before returning to the installed image.
    for (volatile uint8_t* p = (uint8_t*)capture; p < (uint8_t*)(capture + phrase::length); ++p)
        *p = 0;
    watchdog_reboot(0, 0, 20);
    for (;;)
        tight_loop_contents();
}
