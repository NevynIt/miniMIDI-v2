#pragma once
// The same TinyUSB application callbacks are driven by the memory controller
// and the native FS port. Single translation unit, one BridgePort per Pico.
#include "bridge.hpp"
#define MM_INCLUDE_DESCRIPTORS
#include "profile.h"
#include "tusb.h"

namespace usb127 {
using namespace r127;
static BridgePort port;
static const char* identity = "R127-OFFLINE";
static unsigned malformed, writeFault;
static volatile bool streaming = false;
struct UsbCounts {
    uint32_t inFrames = 0, outFrames = 0, inPackets = 0, outPackets = 0;
    uint32_t lo = nominal, hi = nominal;
};
static UsbCounts counts;
static void leave() {
    port.source.leave();
    port.dest.release();
    port.out.flush();
    port.in.flush();
    if (tud_mounted())
        tud_audio_n_fb_set(0, nominal);
}
static void receiveMidi(uint8_t offset) {
    uint8_t p[4];
    for (unsigned budget = 16; budget && tud_midi_packet_read(p); --budget) {
        if (p[0] != (p[1] >> 4) || p[1] < 0x80 || p[1] >= 0xf0) {
            ++malformed;
            continue;
        }
        port.source.push(port.here, offset, p[1], p[2], p[3]);
    }
}
static void transmitMidi() {
    port.dest.drain([](Destination::Msg m) {
        const uint8_t bytes[] = {uint8_t(m.s >> 4), m.s, m.a, m.b};
        return tud_midi_packet_write(bytes);
    });
}
} // namespace usb127

extern "C" {
uint8_t const* tud_descriptor_device_cb() {
    return device_bytes;
}
uint8_t const* tud_descriptor_configuration_cb(uint8_t) {
    return desc_fs_configuration;
}
uint16_t const* tud_descriptor_string_cb(uint8_t id, uint16_t) {
    static uint16_t buf[32];
    if (id >= sizeof(string_desc_arr) / sizeof(*string_desc_arr))
        return nullptr;
    const char* s = id == 3 ? usb127::identity : string_desc_arr[id];
    size_t n = id ? strlen(s) : 1;
    if (n > 31)
        return nullptr;
    buf[0] = 0x300 | (2 + 2 * n);
    buf[1] = 0x409;
    if (id)
        for (size_t j = 0; j < n; ++j)
            buf[j + 1] = s[j];
    return buf;
}
bool tud_audio_get_req_entity_cb(uint8_t rh, tusb_control_request_t const* req) {
    if ((req->wIndex >> 8) != MM_CLOCK)
        return false;
    uint32_t rate = 48000;
    uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0}, valid = 1;
    if (req->wValue == 0x100 && req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(rh, req, &rate, 4);
    if (req->wValue == 0x100 && req->bRequest == 2)
        return tud_audio_buffer_and_schedule_control_xfer(rh, req, range, 14);
    if (req->wValue == 0x200 && req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(rh, req, &valid, 1);
    return false;
}
void tud_audio_feedback_params_cb(uint8_t, uint8_t, audio_feedback_params_t* p) {
    p->sample_freq = 48000;
    p->method = AUDIO_FEEDBACK_METHOD_DISABLED; // our R120 playback queue drives feedback
}
bool tud_audio_set_itf_close_ep_cb(uint8_t, tusb_control_request_t const* req) {
    using namespace usb127;
    if (req->wIndex == MM_CAPTURE)
        port.in.enable(false);
    if (req->wIndex == MM_PLAYBACK) {
        port.out.enable(false);
        tud_audio_n_fb_set(0, nominal);
    }
    return true;
}
bool tud_audio_set_itf_cb(uint8_t, tusb_control_request_t const* req) {
    using namespace usb127;
    if (req->wValue && req->wIndex == MM_CAPTURE) {
        port.in.enable(true);
        Stereo zero{};
        if (tud_audio_write(&zero, sizeof zero) != sizeof zero)
            ++writeFault;
    }
    if (req->wValue && req->wIndex == MM_PLAYBACK) {
        port.out.enable(true);
        tud_audio_n_fb_set(0, nominal);
    }
    return true;
}
bool tud_audio_rx_done_isr(uint8_t, uint16_t bytes, uint8_t, uint8_t, uint8_t) {
    using namespace usb127;
    int16_t pcm[98];
    auto got = tud_audio_read(pcm, sizeof pcm);
    if (streaming) {
        counts.outFrames += bytes / 4;
        ++counts.outPackets;
    }
    if (streaming && port.source.joined) {
        if (got != bytes || got % 4)
            port.out.fault();
        else
            port.out.receive(pcm, got / 4);
        if (counts.lo > port.out.feedback)
            counts.lo = port.out.feedback;
        if (counts.hi < port.out.feedback)
            counts.hi = port.out.feedback;
    }
    return tud_audio_n_fb_set(0, port.out.feedback);
}
bool tud_audio_tx_done_isr(uint8_t, uint16_t bytes, uint8_t, uint8_t, uint8_t) {
    using namespace usb127;
    if (streaming) {
        counts.inFrames += bytes / 4;
        ++counts.inPackets;
    }
    int16_t pcm[98]{};
    unsigned n = streaming && port.source.joined ? port.in.transmit(pcm) : Frames;
    if (tud_audio_write(pcm, 4 * n) != 4 * n)
        ++writeFault;
    return true;
}
void tud_mount_cb() {
    usb127::leave();
    usb127::port.in.enable(false);
    usb127::port.out.enable(false);
}
void tud_umount_cb() {
    tud_mount_cb();
}
void tud_cdc_line_state_cb(uint8_t, bool dtr, bool) {
    if (!dtr)
        usb127::leave();
}
}
