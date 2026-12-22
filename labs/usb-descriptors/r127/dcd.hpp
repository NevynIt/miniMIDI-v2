#pragma once
// Memory DCD adapted from R88. Drive the actual TinyUSB device stack.
#include "memory.hpp"
#include "firmware.hpp"
#include <string>
#include "device/dcd.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <algorithm>
#include <cstring>

namespace {

unsigned opened[256];
struct Xfer {
    uint8_t* p;
    unsigned n;
    bool active;
};
Xfer pending[256];

void poll() {
    tud_task_ext(0, false);
}
void done(unsigned ep, unsigned n) {
    auto& p = pending[ep];
    assert(p.active && n <= p.n);
    p.active = false;
    dcd_event_xfer_complete(0, ep, n, XFER_RESULT_SUCCESS, false);
    poll();
}
std::vector<uint8_t> setup(uint8_t kind, uint8_t op, uint16_t value, uint16_t index, uint16_t n) {
    uint8_t bytes[] = {kind,           op,
                       uint8_t(value), uint8_t(value >> 8),
                       uint8_t(index), uint8_t(index >> 8),
                       uint8_t(n),     uint8_t(n >> 8)};
    dcd_event_setup_received(0, bytes, false);
    poll();
    std::vector<uint8_t> result;
    for (int count = 0; count < 20; ++count) {
        auto ep = pending[128].active ? 128u : 0u;
        auto& p = pending[ep];
        assert(p.active);
        bool status = p.n == 0 && ep == ((kind & 128) ? 0u : 128u);
        if (p.n)
            result.insert(result.end(), p.p, p.p + p.n);
        done(ep, p.n);
        if (status)
            return result;
    }
    assert(false);
    return {};
}
} // namespace
extern "C" {
uint32_t tusb_time_millis_api() {
    return 0;
}
bool dcd_init(uint8_t, tusb_rhport_init_t const*) {
    return true;
}
bool dcd_deinit(uint8_t) {
    return true;
}
void dcd_int_handler(uint8_t) {}
void dcd_int_enable(uint8_t) {}
void dcd_int_disable(uint8_t) {}
void dcd_set_address(uint8_t, uint8_t) {}
void dcd_remote_wakeup(uint8_t) {}
void dcd_connect(uint8_t) {}
void dcd_disconnect(uint8_t) {}
void dcd_sof_enable(uint8_t, bool) {}
bool dcd_edpt_open(uint8_t, const tusb_desc_endpoint_t* ep) {
    unsigned addr = ep->bEndpointAddress;
    assert(!opened[addr]);
    opened[addr] = ep->wMaxPacketSize;
    return true;
}
void dcd_edpt_close_all(uint8_t) {}
void dcd_edpt_clear_stall(uint8_t, uint8_t) {}
void dcd_edpt_stall(uint8_t, uint8_t ep) {
    fprintf(stderr, "Unexpected stall %x\n", ep);
    assert(false);
}
bool dcd_edpt_iso_alloc(uint8_t, uint8_t addr, uint16_t size) {
    assert(!opened[addr]);
    opened[addr] = size;
    return true;
}
bool dcd_edpt_iso_activate(uint8_t, const tusb_desc_endpoint_t* ep) {
    return opened[ep->bEndpointAddress] == ep->wMaxPacketSize;
}
bool dcd_edpt_xfer(uint8_t, uint8_t ep, uint8_t* buf, uint16_t n, bool) {
    assert(!pending[ep].active);
    pending[ep] = {buf, n, true};
    return true;
}
}
using namespace usb127;
static void enumerateDevice(char expected) {
    tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    assert(tusb_init(0, &dev));
    dcd_event_bus_reset(0, TUSB_SPEED_FULL, false);
    poll();
    auto device = setup(128, 6, 0x100, 0, 18);
    assert(device.size() == 18 && device[10] == expected && device[11] == 0x71);
    auto cfg = setup(128, 6, 0x200, 0, 512);
    assert(cfg.size() == sizeof desc_fs_configuration && cfg[4] == 7 &&
           !memcmp(cfg.data(), desc_fs_configuration, cfg.size()));
    setup(0, 9, 1, 0, 0);
    assert(tud_mounted() && std::count_if(opened, opened + 256, [](unsigned n) { return n > 0; }) == 8);
    assert(opened[129] == 196 && opened[2] == 196 && opened[130] == 4 && !opened[6]);
    auto rate = setup(0xa1, 1, 256, 256, 4);
    assert(rate.size() == 4 && rate[0] == 128 && rate[1] == 187);
}
