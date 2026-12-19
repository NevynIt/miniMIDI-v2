#pragma once
#include "tusb.h"
#include "hardware/structs/usb.h"
namespace usb {
constexpr int N = CFG_TUH_DEVICE_MAX + CFG_TUH_HUB + 1;
static bool running;
struct Node {
    uint16_t vid, pid, len;
    uint8_t port, parent, configs, mounts;
    uint8_t desc[1024];
};
static Node tree[N];
static uint32_t gone, tries;
// APC Key 25 mk2 LED-only path. GridPico uses cable 1, Note On channel 7.
// Keep both MIDI IN endpoints closed. Only the local experiment includes ISO.
static uint32_t tx_bytes, tx_errors;
static uint64_t led_end;
static int current = -1;
static bool sending;
static int pending;
static uint8_t address, packet[8];
static bool match_panel(const Node &t) {
    if (t.vid != 0x09e8 || t.pid != 0x004e || t.len != 145)
        return false;
    bool midi = false;
    for (uint i = 0; i + 2 <= t.len;) {
        auto p = t.desc + i;
        if (p[0] < 2 || i + p[0] > t.len)
            return false;
        if (p[1] == 4)
            midi = p[0] >= 9 && p[2] == 1 && p[3] == 0 && p[5] == 1 && p[6] == 3;
        if (midi && p[1] == 5 && p[0] >= 7 && p[2] == 1 && p[3] == 2 && p[4] == 32 && !p[5]) {
            auto next = p + p[0];
            return i + p[0] + 6 <= t.len && next[1] == 0x25 && next[3] == 2;
        }
        i += p[0];
    }
    return false;
}
static void mounted(uint8_t a) {
    if (a >= N)
        return;
    ++tree[a].mounts;
    if (!address && match_panel(tree[a])) {
        tusb_desc_endpoint_t ep{};
        ep.bLength = 7;
        ep.bDescriptorType = 5;
        ep.bEndpointAddress = 1;
        ep.bmAttributes.xfer = TUSB_XFER_BULK;
        ep.wMaxPacketSize = 32;
        if (tuh_edpt_open(a, &ep))
            address = a;
    }
}
static void removed(uint8_t a) {
    ++gone;
    if (a == address) {
        sending = false;
        address = 0;
        current = -1;
    }
}
static void tx_done(tuh_xfer_t *x) {
    sending = false;
    // TinyUSB 0.21 reconstructs the callback transfer without buflen.
    if (x->result == XFER_RESULT_SUCCESS && x->actual_len == x->user_data) {
        tx_bytes += x->actual_len;
        current = pending;
        led_end = time_us_64() + 15000000;
    } else {
        ++tx_errors;
        led_end = time_us_64() + 500000;
    }
}
static bool pad(int number, uint8_t color) {
    uint16_t vid, pid;
    if (!address || sending || number < 0 || number >= 40 || !tuh_mounted(address) ||
        !tuh_vid_pid_get(address, &vid, &pid) || vid != 0x09e8 || pid != 0x004e)
        return false;
    uint n = 0;
    auto push = [&](uint8_t index, uint8_t value) {
        packet[n++] = 0x19;
        packet[n++] = 0x96;
        packet[n++] = index;
        packet[n++] = value;
    };
    if (current >= 0 && current != number)
        push(current, 0);
    push(number, color);
    tuh_xfer_t x{};
    x.daddr = address;
    x.ep_addr = 1;
    x.buflen = n;
    x.user_data = n;
    x.buffer = packet;
    x.complete_cb = tx_done;
    sending = tuh_edpt_xfer(&x);
    if (!sending)
        return false;
    pending = color ? number : -1;
    return true;
}
static void service() {
    if (!running)
        return;
    tuh_task_ext(0, false);
    if (current >= 0 && time_us_64() >= led_end)
        pad(current, 0);
}
} // namespace usb
extern "C" {
void tuh_enum_descriptor_device_cb(uint8_t a, const tusb_desc_device_t *d) {
    if (a >= usb::N)
        return;
    ++usb::tries;
    tuh_bus_info_t bus{};
    tuh_bus_info_get(a, &bus);
    auto &t = usb::tree[a];
    t = {};
    t.vid = d->idVendor;
    t.pid = d->idProduct;
    t.parent = bus.hub_addr;
    t.port = bus.hub_port;
    if (t.vid == 0x09e8)
        busy_wait_ms(50);
}
bool tuh_enum_descriptor_configuration_cb(uint8_t a, uint8_t, const tusb_desc_configuration_t *d) {
    if (a >= usb::N || d->wTotalLength > 1024)
        return false;
    auto &t = usb::tree[a];
    t.len = d->wTotalLength;
    memcpy(t.desc, d, t.len);
    t.configs++;
    if (t.vid == 0x09e8)
        busy_wait_ms(25);
    return true;
}
void tuh_mount_cb(uint8_t a) { usb::mounted(a); }
void tuh_umount_cb(uint8_t a) { usb::removed(a); }
}

#ifdef HUB_WORKBENCH
namespace usb {
static const char *run(const char *s) {
    static char reply[64];
    if (!strcmp(s, "apc"))
        return "APC " HUB_REV "\n";
    if (!strcmp(s, "devices")) {
        unsigned hubs = 0, audio = 0, studio = 0;
        for (int i = 1; i < N; ++i) {
            uint16_t vid, pid;
            if (!tuh_mounted(i) || !tuh_vid_pid_get(i, &vid, &pid))
                continue;
            hubs += vid == 0x0bda && pid == 0x5411;
            audio += vid == 0x001f && pid == 0x0b21;
            studio += vid == 0xcafe && pid == 0x4052;
        }
        snprintf(reply, sizeof reply, "PORTS %u %u %u %u\n", hubs, audio, studio,
                 unsigned(address != 0 && tuh_mounted(address)));
        return reply;
    }
    const bool clear = !strcmp(s, "padOff");
    if (sending || !address)
        return "ERR APC\n";
    if (!clear || current >= 0) {
        const auto before = tx_bytes;
        const int index = clear ? current : 10 * (s[4] - '0') + (s[5] - '0');
        const uint8_t value = clear ? 0 : (s[3] == 'G' ? 21 : (s[3] == 'R' ? 5 : 45));
        if (!pad(index, value))
            return "ERR APC\n";
        const uint64_t deadline = time_us_64() + 80000;
        while (sending && time_us_64() < deadline)
            tuh_task_ext(0, false);
        if (sending || before == tx_bytes)
            return "ERR APC\n";
    }
    snprintf(reply, sizeof reply, "OK %s\n", s);
    return reply;
}
} // namespace usb
#endif
