// TinyUSB foreground transport, adapted from Raspberry Pi debugprobe v2.3.1.
// See licenses/debugprobe-MIT and licenses/transport-BSD.
#include "io.hpp"
#include "pins.h"
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/binary_info.h"
#include "hardware/watchdog.h"
#include "hardware/pio.h"
#include "hardware/structs/padsbank0.h"
#include "hardware/structs/usb.h"
#include "hardware/structs/usb_dpram.h"
#include "device/usbd_pvt.h"
#include "device/dcd.h"
#include <stdio.h>
#include <string.h>
extern "C" {
#include "get_serial.h"
extern volatile uint32_t __StackBottom[], __StackTop[];
}

// The updater validates this marker in the actual UF2, before requesting a reboot.
bi_decl(bi_program_version_string(HUB_BUILD));
#ifdef HUB_FOUR
// Distinct product and marker. The three-port updater must refuse this harness.
bi_decl(bi_program_feature("PROBE-HUB4:RP2040-ZERO:" HUB_BUILD "!"));
static_assert(CFG_TUD_CDC == 5 && CFG_TUD_INTERFACE_MAX >= 11 && CFG_TUD_ENDPPOINT_MAX >= 12);
static_assert(offsetof(usb_device_dpram_t, epx_data) == 0x180);
#else
bi_decl(bi_program_feature("PROBE-HUB:RP2040-ZERO:" HUB_BUILD "!"));
#endif
using namespace hub;
namespace {
constexpr uint8_t outEp = 1, inEp = 0x81;
alignas(4) uint8_t rx[64], tx[64];
bool armed, sending, replyInFlight, restartSent, configured;
bool needReconnect;
uint32_t blockedAt;
unsigned mounts, restartAt, maxLoop, lastLoop;
volatile bool interrupted, outPending;
// A single OUT transfer may complete while the foreground is changing slots.
// Tag it before TinyUSB queues the event. Never infer ownership at dispatch.
volatile unsigned admitted = 1, received = 0;
Line line;
char reply[448];
unsigned lowWater() {
    auto p = __StackBottom + 8; // first 32 bytes are the inaccessible MPU guard
    while (p < __StackTop && *p == 0x57ACFACEu)
        ++p;
    return (p - (__StackBottom + 8)) * 4;
}
struct Zero : Device {
    void release() override {
        dap_release();
        // An IN packet already owned by USB cannot be taken back by clearing a ring.
        if (sending) {
            needReconnect = true;
            blockedAt = time_us_32();
        }
    }
    bool pending() const override {
        // A hardware OUT can already have completed before TinyUSB dispatches its event.
        return sending || needReconnect || interrupted ||
               (usb_dpram->ep_buf_ctrl[1].out & USB_BUF_CTRL_FULL) || outPending;
    }
    bool reset(unsigned s, bool run) override { return dap_reset(s, run); }
    bool uart(unsigned s, bool on) override { return bridge_enable(s, on); }
    unsigned now() const override { return time_us_32() / 1000u; }
    void pads(unsigned &pulls, unsigned &driven) const {
        pulls = driven = 0;
        for (unsigned i = 0; i < 30; i++)
            if (signal_mask() & BIT_PIN(i)) {
                if (pads_bank0_hw->io[i] & (PADS_BANK0_GPIO0_PUE_BITS | PADS_BANK0_GPIO0_PDE_BITS))
                    pulls |= BIT_PIN(i);
                if (io_bank0_hw->io[i].status & IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)
                    driven |= BIT_PIN(i);
            }
    }
    void resources(char *out, size_t cap) const override {
        unsigned pulls, driven;
        pads(pulls, driven);
        snprintf(out, cap,
                 "usb=%u mounts=%u reset=%s oe=%08x pulls=%08x pio0=%u pio1=%u dma=0 stack_free=%u "
                 "loop_us=%u",
                 tud_ready(), mounts, watchdog_caused_reboot() ? "watchdog" : "power_or_run",
                 driven, pulls, unsigned(pio0->ctrl & 15), unsigned(pio1->ctrl & 15), lowWater(),
                 maxLoop);
    }
} board;
Hub state(board);

void stop() {
    state.lost();
    admitted = state.epoch;
    line.clear();
    replyInFlight = restartSent = false;
    restartAt = 0;
}

void arm() {
    if (!configured || armed || state.count >= Hub::depth || state.action != Action::none ||
        interrupted)
        return;
    armed = usbd_edpt_xfer(0, outEp, rx, sizeof rx);
}
void init() {}
bool deinit() { return true; }
void reset(uint8_t) {
    outPending = false;
    configured = armed = sending = needReconnect = false;
    stop();
}
uint16_t openDap(uint8_t root, tusb_desc_interface_t const *itf, uint16_t size) {
    if (itf->bInterfaceNumber || itf->bInterfaceClass != TUSB_CLASS_VENDOR_SPECIFIC ||
        itf->bNumEndpoints != 2 || size < TUD_VENDOR_DESC_LEN)
        return 0;
    auto ep = reinterpret_cast<tusb_desc_endpoint_t const *>(itf + 1);
    if (!usbd_edpt_open(root, ep) || !usbd_edpt_open(root, ep + 1))
        return 0;
    configured = true;
    return TUD_VENDOR_DESC_LEN;
}
bool control(uint8_t, uint8_t, tusb_control_request_t const *) { return false; }
bool complete(uint8_t, uint8_t ep, xfer_result_t result, uint32_t len) {
    if (ep == inEp) {
        sending = false;
        needReconnect = false;
        return true;
    }
    if (ep != outEp)
        return false;
    outPending = false;
    armed = false;
    if (result == XFER_RESULT_SUCCESS && !interrupted && !needReconnect)
        state.enqueue(rx, len, received);
    else
        ++state.stale;
    arm();
    return true;
}
const usbd_class_driver_t driver = {"DAP",   init,    deinit,   reset,
                                    openDap, control, complete, nullptr};
void sendReply() {
    // At most one reply at a time, so the final TX completion belongs to this line.
    size_t n = strlen(reply);
    reply[n++] = '\n';
    replyInFlight = true;
    if (tud_cdc_n_write(0, reply, n) != n) {
        ++state.faults;
        state.action = Action::none;
    }
    tud_cdc_n_write_flush(0);
}
void commands() {
    if (replyInFlight || !tud_cdc_n_connected(0) || usbd_edpt_busy(0, 0x83) ||
        state.action != Action::none)
        return;
    for (unsigned i = 0; i < 128 && tud_cdc_n_available(0); ++i) {
        if (!line.feed((char)tud_cdc_n_read_char(0)))
            continue;
        if (line.invalid || !line.n)
            strcpy(reply, "ERR LINE");
        else {
            state.command(line.text, reply, sizeof(reply) - 1);
            admitted = state.epoch;
        }
        line.clear();
        sendReply();
        if (state.action != Action::none) {
            // No later command or UART operation may get ahead of BOOTSEL.
            state.invalidate();
            for (unsigned s = 1; s <= HUB_PORTS; s++)
                if (board.ports[s - 1].enabled)
                    board.uart(s, false);
            restartAt = time_us_32();
        }
        return;
    }
}
void poll() {
    tud_task_ext(0, false);
    if (interrupted) {
        interrupted = false;
        stop();
        if (tud_mounted()) {
            tud_cdc_n_read_flush(0);
            tud_cdc_n_write_clear(0);
        }
    }
    if (!tud_ready())
        return;
    commands();
    if (state.action != Action::none) {
        unsigned elapsed = time_us_32() - restartAt;
        if (restartSent && elapsed >= 30000) {
            unsigned pulls, driven;
            board.pads(pulls, driven);
            if (pulls || driven) {
                ++state.faults;
                stop();
                state.log(Event::fault);
                return;
            }
            tud_disconnect();
            if (state.action == Action::bootsel)
                rom_reset_usb_boot(0, 0);
            watchdog_reboot(0, 0, 10);
            while (true)
                tight_loop_contents();
        }
        if (elapsed > 500000) {
            stop();
            ++state.faults;
            tud_cdc_n_write_clear(0);
        }
        return;
    }
    if (needReconnect) {
        // A dead reader may own a pending response forever. Only re-enumerate
        // in that exceptional case, after giving the control reply time to drain.
        if (time_us_32() - blockedAt > 150000 &&
            (!replyInFlight || time_us_32() - blockedAt > 500000)) {
            blockedAt = time_us_32();
            tud_disconnect();
            sleep_ms(25);
            tud_connect();
        }
        return;
    }
    bridge_poll();
    arm();
    Packet p;
    if (!sending && !interrupted && state.pop(p)) {
        arm();
        unsigned len = dap_execute(state, p, tx);
        if (!interrupted && state.current(p) && len && len <= sizeof tx) {
            sending = usbd_edpt_xfer(0, inEp, tx, len);
            if (!sending) {
                ++state.faults;
                stop();
            }
        }
    }
}
} // namespace

extern "C" void __real_dcd_event_handler(dcd_event_t const *, bool);
extern "C" void __wrap_dcd_event_handler(dcd_event_t const *event, bool isr) {
    if (event->event_id == DCD_EVENT_XFER_COMPLETE && event->xfer_complete.ep_addr == outEp) {
        received = admitted;
        outPending = true;
    }
    __real_dcd_event_handler(event, isr);
}

extern "C" usbd_class_driver_t const *usbd_app_driver_get_cb(uint8_t *n) {
    *n = 1;
    return &driver;
}
extern "C" void tud_event_hook_cb(uint8_t, uint32_t event, bool) {
    if (event == DCD_EVENT_BUS_RESET || event == DCD_EVENT_UNPLUGGED || event == DCD_EVENT_SUSPEND)
        interrupted = true;
}
extern "C" bool hub_interrupted() { return interrupted; }
extern "C" void tud_mount_cb() {
    ++mounts;
    state.log(Event::mount);
}
extern "C" void tud_cdc_tx_complete_cb(uint8_t i) {
    if (!i && replyInFlight && tud_cdc_n_write_available(0) == CFG_TUD_CDC_TX_BUFSIZE) {
        replyInFlight = false;
        if (state.action != Action::none)
            restartSent = true;
    }
}
extern "C" void tud_cdc_line_state_cb(uint8_t i, bool dtr, bool) {
    if (!i && !dtr) {
        line.clear();
        tud_cdc_n_read_flush(0);
#ifdef HUB_FOUR
        // The spare requires an owner throughout a commissioned session.
        // Defer cleanup to poll(), outside the TinyUSB line-state callback.
        if (state.action == Action::none)
            interrupted = true;
#endif
    }
}
extern "C" void tud_cdc_line_coding_cb(uint8_t i, cdc_line_coding_t const *c) {
    if (i && i <= HUB_PORTS)
        bridge_coding(i, *c);
}
int main() {
    uint32_t sp;
    asm volatile("mrs %0, msp" : "=r"(sp));
    for (auto p = __StackBottom + 8; p < (uint32_t *)(sp - 128); ++p)
        *p = 0x57ACFACEu;
    for (unsigned i = 0; i < 30; i++)
        if (signal_mask() & BIT_PIN(i)) {
            gpio_init(i);
            gpio_disable_pulls(i);
        }
    usb_serial_init();
    board.serial = usb_serial;
    dap_init();
    bridge_init(state);
    tusb_init();
    watchdog_enable(1500, false);
    for (;;) {
        uint32_t now = time_us_32();
        if (lastLoop && now - lastLoop > maxLoop)
            maxLoop = now - lastLoop;
        lastLoop = now;
        poll();
        watchdog_update();
    }
}
