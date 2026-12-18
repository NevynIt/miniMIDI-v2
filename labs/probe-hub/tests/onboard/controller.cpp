// RP2040 test-only controller. No USB PHY, drive, reset interface or hardware IRQ.
#include "controller.hpp"
#include "pico/stdlib.h"
#include "hardware/resets.h"
#include "hardware/structs/usb.h"
#include "hardware/structs/usb_dpram.h"
#include "hardware/watchdog.h"
#include "tusb.h"
#include "device/dcd.h"
#include <cstring>

extern "C" {
Mailbox __scratch_x("test") mailbox = {};
void __real_tud_task_ext(uint32_t, bool);
void __real_watchdog_enable(uint32_t, bool);
void __wrap_watchdog_enable(uint32_t ms, bool) { __real_watchdog_enable(ms, true); }
// The test can check handoff up to the ROM call without exposing target USB.
void __wrap_rom_reset_usb_boot(uint32_t, uint32_t) {
    watchdog_hw->scratch[1] = 0xb0070000 | (watchdog_hw->scratch[3] & 0xffff);
    watchdog_reboot(0, 0, 10);
    for (;;)
        tight_loop_contents();
}
}

namespace {
struct Transfer {
    uint8_t *buf;
    uint16_t len;
    bool armed;
};
Transfer wire[32];
Transfer &transfer(uint8_t ep) { return wire[(ep & 15) + ((ep & 128) ? 16 : 0)]; }
uint32_t start;
bool posted;

void complete(uint8_t ep, unsigned n) {
    transfer(ep).armed = false;
    dcd_event_xfer_complete(0, ep, n, XFER_RESULT_SUCCESS, false);
}
void setup(uint8_t type, uint8_t request, uint8_t value, uint8_t index, uint8_t length = 0) {
    const uint8_t bytes[] = {type, request, value, 0, index, 0, length, 0};
    dcd_event_setup_received(0, bytes, false);
}
void resetBus() {
    memset(wire, 0, sizeof wire);
    mailbox.phase = 0;
    mailbox.endpoints = 0;
}
bool configure() {
    auto &p = mailbox.phase;
    if (p >= 7)
        return true;
    if (ready(0x80)) {
        complete(0x80, 0);
        return false;
    }
    if (p == 0)
        dcd_event_bus_reset(0, TUSB_SPEED_FULL, false);
    else if (p == 1)
        setup(0, 9, 1, 0); // SET_CONFIGURATION
    else if (p <= 5)
        setup(0x21, 0x22, 1, 1 + 2 * (p - 2)); // DTR on all four CDCs
    else if (!tud_ready() || !ready(1) || !ready(3))
        return false;
    ++p;
    return false;
}
void finish(bool ok) {
    mailbox.us = time_us_32() - start;
    __compiler_memory_barrier();
    mailbox.state = ok ? Done : Failed;
}
void drive() {
    auto &m = mailbox;
    ++m.loops;
    if (!configure())
        return;
    if (m.state == Request) {
        __compiler_memory_barrier();
        start = time_us_32();
        m.size = 0;
        m.state = Busy;
        posted = false;
        watchdog_hw->scratch[3] = 0;
        if (m.count > sizeof m.input)
            return finish(false);
        if (m.op == Load)
            beginLoad(start);
        if (m.op == Hang)
            for (;;)
                tight_loop_contents();
    }
    if (m.state != Busy)
        return;
    uint32_t now = time_us_32();
    if (m.op == Load) {
        if (runLoad(now))
            finish(true);
        return;
    }
    if (now - start > 1000000)
        return finish(false);
    if (!posted) {
        switch (m.op) {
        case Line:
        case Starve:
            if (!deliver(3, m.input, m.count))
                return;
            break;
        case Packet:
        case Deferred:
        case Orphan:
            if (!deliver(1, m.input, m.count))
                return;
            break;
        case LineCoding:
            if (m.count != 8 || m.input[0] > 3)
                return finish(false);
            setup(0x21, 0x20, 0, 1 + 2 * m.input[0], 7);
            break;
        case ResetBus:
            resetBus();
            break;
        case Loopback:
            loopback();
            break;
        default:
            return finish(false);
        }
        posted = true;
        return;
    }
    switch (m.op) {
    case Starve: // Leave the reply unconsumed beyond the BOOTSEL acknowledgement deadline.
        if (now - start < 550000)
            return;
        [[fallthrough]];
    case Line:
    case Packet: {
        int n = receive(m.op == Packet ? 0x81 : 0x83, m.output + m.size, sizeof m.output - m.size);
        if (n < 0)
            return;
        m.size += n;
        if (m.op == Packet || (m.size && m.output[m.size - 1] == '\n')) {
            if (m.op == Line && m.size > 10 && !memcmp(m.output, "OK BOOTSEL", 10))
                watchdog_hw->scratch[3] = 0xacac;
            finish(true);
        }
        break;
    }
    case Orphan:
        if (ready(0x81))
            finish(true);
        break;
    case LineCoding:
        if (ready(0))
            deliver(0, m.input + 1, 7);
        else if (ready(0x80)) {
            complete(0x80, 0);
            finish(true);
        }
        break;
    default:
        finish(true);
        break;
    }
}
} // namespace
bool ready(uint8_t ep) { return transfer(ep).armed; }
bool deliver(uint8_t ep, const void *src, unsigned n) {
    auto &t = transfer(ep);
    if (!t.armed || n > t.len)
        return false;
    if (n)
        memcpy(t.buf, src, n);
    complete(ep, n);
    return true;
}
int receive(uint8_t ep, void *dest, unsigned cap) {
    auto &t = transfer(ep);
    if (!t.armed)
        return -1;
    auto n = t.len;
    if (n > cap) {
        ++mailbox.failures;
        return -1;
    }
    if (n)
        memcpy(dest, t.buf, n);
    complete(ep, n);
    return n;
}

extern "C" {
void __wrap_tud_task_ext(uint32_t timeout, bool isr) {
    drive();
    __real_tud_task_ext(timeout, isr);
}
bool dcd_init(uint8_t, const tusb_rhport_init_t *) {
    // The production pending() check reads this DPRAM word. Leave the USB
    // controller disabled and the pull-up disconnected throughout the test.
    reset_block(RESETS_RESET_USBCTRL_BITS);
    unreset_block_wait(RESETS_RESET_USBCTRL_BITS);
    usb_dpram->ep_buf_ctrl[1].out = 0;
    mailbox.usb = usb_hw->main_ctrl;
    mailbox.magic = 0x48554254;
    mailbox.boots = ++watchdog_hw->scratch[2];
    mailbox.lastExit = watchdog_hw->scratch[1];
    watchdog_hw->scratch[1] = 0;
    watchdog_hw->scratch[3] = 0;
    resetBus();
    return true;
}
void dcd_int_enable(uint8_t) {}
void dcd_int_disable(uint8_t) {}
void dcd_set_address(uint8_t, uint8_t) {}
void dcd_remote_wakeup(uint8_t) {}
void dcd_connect(uint8_t) { resetBus(); }
void dcd_disconnect(uint8_t) {}
void dcd_sof_enable(uint8_t, bool) {}
bool dcd_edpt_open(uint8_t, tusb_desc_endpoint_t const *desc) {
    if (desc->bEndpointAddress == 0)
        return false;
    ++mailbox.endpoints;
    return true;
}
void dcd_edpt_close_all(uint8_t) { resetBus(); }
bool dcd_edpt_xfer(uint8_t, uint8_t ep, uint8_t *buffer, uint16_t n) {
    auto &t = transfer(ep);
    if (t.armed) {
        ++mailbox.failures;
        return false;
    }
    t = {buffer, n, true};
    return true;
}
void dcd_edpt_stall(uint8_t, uint8_t) { ++mailbox.failures; }
void dcd_edpt_clear_stall(uint8_t, uint8_t) {}
}
