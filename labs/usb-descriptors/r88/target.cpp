// One fixed 48-frame packet per USB frame, synthesized locally. No I2S,
// physical audio pins or audio OUT endpoint in this personality.
#include "hooks.hpp"
#include "solo.hpp"
#include "solo_desc.hpp"
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/unique_id.h"
#include "pico/multicore.h"
#include "hardware/structs/usb.h"
#include "hardware/structs/usb_dpram.h"
#include "hardware/watchdog.h"
#include "tusb.h"
#include <new>
#include <cstring>
#include <cstdio>

namespace r88 {
namespace {
Solo* unit;
bool capturing;
char uid[17];
unsigned errors;
void shellCore() {
    while (true) {
        alive();
        unit->worker();
        busy_wait_us_32(60);
    }
}
void line(const char* s) {
    if (!strcmp(s, "status")) {
        char result[132];
        auto st = unit->player.state;
        snprintf(result, sizeof result,
                 "solo level=%u rev=%u voices=%u frames=%u midi=%u capture=%u errors=%u\n", st.level,
                 st.revision, st.voices, st.frames, st.received, unsigned(capturing), errors);
        tud_cdc_write_str(result);
    } else if (!unit->submit(s))
        tud_cdc_write_str("ERR line\n");
}
} // namespace
const uint8_t* device() {
    return solo_usb::device;
}
const uint8_t* config() {
    return solo_usb::config;
}
const uint16_t* string(uint8_t id) {
    static uint16_t desc[32];
    if (!id) {
        desc[0] = 0x0304;
        desc[1] = 0x0409;
        return desc;
    }
    if (id >= std::size(solo_usb::names))
        return nullptr;
    auto s = id == 3 ? uid : solo_usb::names[id];
    auto n = std::min<size_t>(31, strlen(s));
    desc[0] = 0x0302 + 2 * n;
    for (unsigned i = 0; i < n; ++i)
        desc[i + 1] = s[i];
    return desc;
}
void disconnect(bool bus) {
    if (bus)
        capturing = false;
    unit->disconnect(bus);
}
void closeStream() {
    capturing = false;
}
bool transmit() {
    int16_t mono[48];
    capturing = true;
    unit->player.render(mono);
    if (tud_audio_write(mono, sizeof mono) != sizeof mono)
        ++errors;
    return true;
}
[[noreturn]] void startSolo(uint32_t* stack, unsigned size) {
    // Solo and Studio never run at the same time. Reuse Studio's existing
    // startup area, including a separate, bounded stack for the Lua worker.
    static_assert(sizeof(Solo) <= 4096 && alignof(Solo) <= 8);
    unit = new (stack) Solo{};
    pico_get_unique_board_id_string(uid, sizeof uid);
    multicore_launch_core1_with_stack(shellCore, stack + 1024, size - 4096);
    tusb_init();
    uint32_t next = time_us_32() + 1000;
    for (;;) {
        poll();
        if (tud_task_event_ready())
            tud_task_ext(0, false);
        auto now = time_us_32();
        if (capturing)
            next = now + 1000;
        else if (int32_t(now - next) >= 0) {
            int16_t mono[48];
            unit->player.render(mono);
            next = now + 1000;
        }
        if (!tud_mounted())
            continue;
        uint8_t packet[4];
        for (unsigned n = 0; n < 12 && tud_midi_packet_read(packet); ++n)
            if (!unit->player.packet(packet))
                ++errors;
        if (tud_cdc_write_available() >= 192) {
            if (auto reply = unit->collect()) {
                tud_cdc_write_str(reply);
                tud_cdc_write_str("\n");
                tud_cdc_write_flush();
            }
        }
        if (tud_cdc_connected() && !unit->stage.load() && tud_cdc_write_available() >= 192)
            for (unsigned n = 0; n < 64 && tud_cdc_available(); ++n) {
                int c = tud_cdc_read_char();
                receive(c, line);
                if (c == '\n' || c == '\r')
                    break;
            }
    }
}
} // namespace r88

#ifdef R88_BOTH
#include "profile.h"
extern "C" unsigned r88_audio_len() {
    return r88::solo() ? 118 : MM_AUDIO_LEN;
}
#endif
#ifdef R88_MIN
extern void pico_drive_mount();
extern "C" {
uint8_t const* tud_descriptor_device_cb() {
    return r88::device();
}
uint8_t const* tud_descriptor_configuration_cb(uint8_t) {
    return r88::config();
}
uint16_t const* tud_descriptor_string_cb(uint8_t i, uint16_t) {
    return r88::string(i);
}
void tud_cdc_line_state_cb(uint8_t, bool dtr, bool) {
    if (!dtr)
        r88::detached(false);
}
void tud_mount_cb() {
    pico_drive_mount();
}
void tud_umount_cb() {
    r88::detached(true);
}
bool tud_audio_tx_done_pre_load_cb(uint8_t, uint8_t, uint8_t, uint8_t) {
    return r88::transmit();
}
bool tud_audio_set_itf_close_EP_cb(uint8_t, tusb_control_request_t const* req) {
    if (req->wIndex != 1)
        return false;
    auto mask = save_and_disable_interrupts();
    usb_dpram->ep_ctrl[0].in = 0;
    usb_dpram->ep_buf_ctrl[1].in = 0;
    restore_interrupts(mask);
    r88::closeStream();
    return true;
}
bool tud_audio_get_req_entity_cb(uint8_t port, tusb_control_request_t const* req) {
    if ((req->wIndex >> 8) != 1)
        return false;
    uint32_t rate = 48000;
    uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0}, valid = 1;
    if (req->wValue == 0x100 && req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, &rate, 4);
    if (req->wValue == 0x100 && req->bRequest == 2)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, range, 14);
    return req->wValue == 0x200 && req->bRequest == 1 &&
           tud_audio_buffer_and_schedule_control_xfer(port, req, &valid, 1);
}
}
int main() {
    r88::boot();
    alignas(8) static uint32_t stack[7168];
    r88::startSolo(stack, sizeof stack);
}
#endif
