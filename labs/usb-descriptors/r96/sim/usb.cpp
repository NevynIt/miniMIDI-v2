// Memory host controller. The real pinned TinyUSB host core, VIA-adjusted hub
// driver, MIDI driver, endpoint FIFOs and R96 callbacks run above this layer.
#include "../fixture.hpp"
#include "tusb.h"
#include "host/hcd.h"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
uint32_t ms;
uint32_t time_us_32() {
    return ms * 1000;
}
} // namespace
#include "../midi.hpp"
namespace r96 {
struct Controller : MidiBus {
    bool device() { return true; }
    void serviceDevice() {}
    bool pio() {
        tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
        return tusb_init(1, &host);
    }
} bus;
Host host(bus);
Port ports[CFG_TUH_DEVICE_MAX + 1]{};
uint32_t configs;
} // namespace r96
#include "../callbacks.hpp"

namespace {
using namespace r96;
using namespace r96::fixture;
constexpr Byte hubCfg[] = {9, 2, 25, 0, 1, 1, 0, 0xe0, 0, 9, 4, 0, 0, 1, 9, 0, 0, 0, 7, 5, 129, 3, 1, 0, 12};
constexpr Byte hubDesc[] = {9, 41, 4, 0, 0, 1, 0, 0, 255};
struct Device {
    uint16_t vid, pid;
    bridge::Bytes cfg;
    Byte addr{}, connected{}, change{};
} nodes[] = {{0x2109, 0x2817, hubCfg},
             {0x2e8a, 10, bravo},
             {0x001f, 0x0b21, replay::cfg0},
             {0x09e8, 0x004e, replay::cfg2},
             {0xf00d, 0x0096, replay::cfg2}};
struct Pending {
    Byte addr{}, ep{};
    Byte* buffer{};
    unsigned size{};
    void done(unsigned n) {
        assert(buffer && n <= size);
        buffer = nullptr;
        hcd_event_xfer_complete(addr, ep, n, XFER_RESULT_SUCCESS, false);
    }
} interrupt, in, out;
unsigned port0 = 0, viaRequests = 0;
tusb_control_request_t control{};
void tick(int steps = 1) {
    for (int i = 0; i < steps; i++) {
        ++ms;
        host.poll();
    }
}
void connect(int slot, bool on = true) {
    nodes[slot].connected = on;
    nodes[slot].change = 1;
    assert(interrupt.buffer);
    *interrupt.buffer = 1u << slot;
    interrupt.done(1);
    tick(500);
    assert(interrupt.buffer);
    assert(ports[nodes[slot].addr].mounted == on);
}
unsigned answer(Byte addr, Byte* buf, unsigned len) {
    auto& c = control;
    auto port = c.wIndex < 5 ? c.wIndex : 0;
    const Byte lang[] = {4, 3, 9, 4};
    auto& n = nodes[port0];
    const Byte dev[] = {18,
                        1,
                        0,
                        2,
                        Byte(port0 ? 0 : 9),
                        0,
                        0,
                        64,
                        Byte(n.vid),
                        Byte(n.vid >> 8),
                        Byte(n.pid),
                        Byte(n.pid >> 8),
                        0,
                        1,
                        0,
                        0,
                        0,
                        1};
    const Byte status[] = {Byte(nodes[port].connected ? 3 : 0), 1, nodes[port].change, 0};
    bridge::Bytes reply;
    if (c.bRequest == 6 && c.wValue == 0x100)
        reply = dev;
    else if (c.bRequest == 6 && c.wValue == 0x300)
        reply = lang;
    else if (c.bRequest == 6 && c.wValue == 0x200)
        reply = n.cfg;
    else if (c.bRequest == 6 && c.wValue == 0x2900) {
        assert(addr == nodes[0].addr);
        ++viaRequests;
        reply = hubDesc;
    } else if (c.bRequest == 0 && c.bmRequestType == 0xa3)
        reply = status;
    else
        assert(false);
    len = std::min<unsigned>(len, reply.size());
    std::memcpy(buf, reply.data(), len);
    return len;
}
} // namespace
extern "C" {
uint32_t tusb_time_millis_api() {
    return ms;
}
void tusb_time_delay_ms_api(uint32_t delta) {
    ms += delta;
}
bool hcd_init(uint8_t root, const tusb_rhport_init_t*) {
    return root == 1;
}
bool hcd_deinit(uint8_t) {
    return true;
}
void hcd_int_enable(uint8_t) {}
void hcd_int_disable(uint8_t) {}
uint32_t hcd_frame_number(uint8_t) {
    return ms;
}
bool hcd_port_connect_status(uint8_t) {
    return true;
}
void hcd_port_reset(uint8_t) {
    port0 = 0;
}
void hcd_port_reset_end(uint8_t) {}
tusb_speed_t hcd_port_speed_get(uint8_t) {
    return TUSB_SPEED_FULL;
}
void hcd_device_close(uint8_t, uint8_t addr) {
    for (auto p : {&interrupt, &in, &out})
        if (p->addr == addr)
            *p = {};
}
bool hcd_edpt_open(uint8_t, uint8_t addr, tusb_desc_endpoint_t const* ep) {
    // All non-control pipes must belong to the hub or the dual-cable ports.
    assert(!ep->bEndpointAddress || (addr != nodes[1].addr && addr != nodes[2].addr));
    return true;
}
bool hcd_edpt_close(uint8_t, uint8_t, uint8_t) {
    return true;
}
bool hcd_edpt_abort_xfer(uint8_t, uint8_t, uint8_t) {
    return true;
}
bool hcd_edpt_clear_stall(uint8_t, uint8_t, uint8_t) {
    return true;
}
bool hcd_setup_send(uint8_t, uint8_t addr, const uint8_t setup[8]) {
    std::memcpy(&control, setup, 8);
    auto& c = control;
    if (c.bRequest == 5)
        nodes[port0].addr = c.wValue;
    if (c.bmRequestType == 0x23 && c.bRequest == 3 && c.wValue == 4) {
        port0 = c.wIndex;
        nodes[port0].change = 16;
    }
    if (c.bmRequestType == 0x23 && c.bRequest == 1)
        nodes[c.wIndex].change = 0;
    hcd_event_xfer_complete(addr, 0, 8, XFER_RESULT_SUCCESS, false);
    return true;
}
bool hcd_edpt_xfer(uint8_t, uint8_t addr, uint8_t ep, uint8_t* buf, uint16_t size) {
    if ((ep & 127) && size) {
        auto& pending = addr == nodes[0].addr ? interrupt : (ep & 128) ? in : out;
        assert(!pending.buffer);
        pending = {addr, ep, buf, size};
    } else {
        unsigned n = size ? answer(addr, buf, size) : 0;
        hcd_event_xfer_complete(addr, ep, n, XFER_RESULT_SUCCESS, false);
    }
    return true;
}
}
int main() {
    using namespace r96;
    assert(host.begin(true) && host.hosting());
    hcd_event_device_attach(1, false);
    tick(500);
    assert(viaRequests == 1 && interrupt.buffer);
    connect(1);
    connect(2);
    assert(ports[nodes[1].addr].cdc && ports[nodes[2].addr].audio);
    assert(!host.online(Origin::Apc) && !host.online(Origin::Guest));
    for (unsigned port : {3u, 4u, 3u}) {
        Origin o = port == 3 ? Origin::Apc : Origin::Sim;
        connect(port);
        auto id = host.session(o);
        assert(attached(id) && in.buffer && !out.buffer);
        Packet phrase[] = {key, pedal, pad, knob, up, off};
        assert(sizeof phrase <= in.size);
        std::memcpy(in.buffer, phrase, sizeof phrase);
        in.done(sizeof phrase);
        tick();
        unsigned i = 0;
        host.drain([](Origin, uint32_t) { assert(false); },
                   [&](const Event& e) {
                       assert(e.session == id && e.origin == o && i < std::size(phrase));
                       auto p = phrase[i++];
                       assert(e.cable == p[0] >> 4 && e.status == p[1] && e.data1 == p[2] && e.data2 == p[3]);
                   });
        assert(i == std::size(phrase));
        Lamps led;
        auto& counts = host.count[slot(o)];
        unsigned blocked = counts.busy, sent = 0;
        // Hold the first real endpoint buffer until TinyUSB's TX FIFO fills.
        for (int t = 0; t < 20; ++t) {
            led.paint(host, o, lamp);
            tick();
            if (t >= 8 && out.buffer) {
                for (unsigned j = 0; j < out.size; j += 4)
                    assert(sent < 55 && !memcmp(out.buffer + j, lamp(sent++).data(), 4));
                out.done(out.size);
            }
        }
        tick();
        assert(sent == 55 && counts.busy > blocked && counts.tx == counts.completed);
        connect(port, false);
        assert(!host.online(o) && !in.buffer && !out.buffer);
        bool retired = false;
        host.drain([&](Origin orig, uint32_t old) { retired = orig == o && old == id; },
                   [](const Event&) { assert(false); });
        assert(retired && ports[nodes[1].addr].mounted && ports[nodes[2].addr].mounted);
    }
    printf("TinyUSB memory HCD • %u configs, Bravo and audio idle, mk2 → Sim → mk2. 18 dual-cable events, "
           "165 lamp packets under TX stalls.\n",
           unsigned(configs));
}
