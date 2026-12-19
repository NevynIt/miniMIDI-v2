// Fixed 48 kHz UAC2 source. Adapted from USB Descriptors' clock and capture
// callbacks, with no playback, volume controls or class drivers besides audio.
#include "pico/stdlib.h"
#include "hardware/structs/usb.h"
#include "hardware/sync.h"
#include "tusb.h"
#include "usb.hpp"

namespace usb {
mm::Capture track;
bool streaming, finished;
unsigned packets, bad, maxGap;
static uint32_t last;
char serial[17]{};
void reset() {
    track.reset();
    finished = false;
    packets = bad = maxGap = last = 0;
}
void service() { tud_task(); }
void start() { tusb_init(); }
} // namespace usb
namespace {
constexpr unsigned channels = CFG_TUD_AUDIO_FUNC_1_N_CHANNELS_TX;
constexpr unsigned packetSize = CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX;
constexpr unsigned total = TUD_CONFIG_DESC_LEN + CFG_TUD_AUDIO_FUNC_1_DESC_LEN;
constexpr uint16_t pid = channels == 4 ? 0x40b2 : 0x40b3;
const tusb_desc_device_t device = {sizeof(tusb_desc_device_t),
                                   TUSB_DESC_DEVICE,
                                   0x0200,
                                   TUSB_CLASS_MISC,
                                   MISC_SUBCLASS_COMMON,
                                   MISC_PROTOCOL_IAD,
                                   64,
                                   0xcafe,
                                   pid,
                                   0x0100,
                                   1,
                                   2,
                                   3,
                                   1};
const uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, total, 0, 100),
    TUD_AUDIO_DESC_IAD(0, 2, 0),
    TUD_AUDIO_DESC_STD_AC(0, 0, 0),
    TUD_AUDIO_DESC_CS_AC(0x0200, AUDIO_FUNC_MICROPHONE, 8 + 17 + 12, 0),
    TUD_AUDIO_DESC_CLK_SRC(4, AUDIO_CLOCK_SOURCE_ATT_INT_FIX_CLK, AUDIO_CTRL_R, 0, 0),
    TUD_AUDIO_DESC_INPUT_TERM(1, AUDIO_TERM_TYPE_IN_GENERIC_MIC, 0, 4, channels, 0, 0, 0, 0),
    TUD_AUDIO_DESC_OUTPUT_TERM(3, AUDIO_TERM_TYPE_USB_STREAMING, 0, 1, 4, 0, 0),
    TUD_AUDIO_DESC_STD_AS_INT(1, 0, 0, 0),
    TUD_AUDIO_DESC_STD_AS_INT(1, 1, 1, 0),
    TUD_AUDIO_DESC_CS_AS_INT(3, 0, AUDIO_FORMAT_TYPE_I, AUDIO_DATA_FORMAT_TYPE_I_PCM, channels, 0, 0),
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2, 16),
    TUD_AUDIO_DESC_STD_AS_ISO_EP(0x81, (channels == 4 ? 0x05 : 0x0d), packetSize, 1),
    TUD_AUDIO_DESC_CS_AS_ISO_EP(0, 0, 0, 0)};
static_assert(sizeof(config) == total);
} // namespace
extern "C" {
uint8_t const *tud_descriptor_device_cb() { return reinterpret_cast<const uint8_t *>(&device); }
uint8_t const *tud_descriptor_configuration_cb(uint8_t) { return config; }
uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t) {
    static uint16_t desc[32];
    const char *names[] = {"", "miniMIDI", channels == 4 ? "miniMIDI R02" : "miniMIDI Switchback",
                           usb::serial};
    if (index >= 4)
        return nullptr;
    unsigned n = 0;
    if (index == 0)
        desc[++n] = 0x0409;
    else
        for (const char *p = names[index]; *p && n < 31; p++)
            desc[++n] = uint8_t(*p);
    desc[0] = uint16_t((3 << 8) | (2 + 2 * n));
    return desc;
}
bool tud_audio_get_req_entity_cb(uint8_t port, tusb_control_request_t const *req) {
    if (req->wIndex != 0x400 || req->wValue != 0x100)
        return false;
    uint32_t rate = 48000;
    uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0};
    if (req->bRequest == 1)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, &rate, 4);
    if (req->bRequest == 2)
        return tud_audio_buffer_and_schedule_control_xfer(port, req, range, sizeof range);
    return false;
}
bool tud_audio_set_itf_cb(uint8_t, tusb_control_request_t const *req) {
    if (req->wIndex == 1)
        usb::streaming = req->wValue == 1;
    return true;
}
void tud_umount_cb() { usb::streaming = false; }
bool tud_audio_set_itf_close_EP_cb(uint8_t, tusb_control_request_t const *) {
    // TinyUSB 86ad6e56 keeps the last ISO packet armed after alternate close.
    // Same workaround as usb-descriptors/firmware/device.cpp, EP1 IN only.
    usb::streaming = false;
    const auto irq = save_and_disable_interrupts();
    usb_dpram->ep_ctrl[0].in = 0;
    usb_dpram->ep_buf_ctrl[1].in = 0;
    restore_interrupts(irq);
    return true;
}
bool tud_audio_tx_done_pre_load_cb(uint8_t, uint8_t, uint8_t, uint8_t) {
    const auto t = time_us_32();
    if (usb::last && t - usb::last > usb::maxGap)
        usb::maxGap = t - usb::last;
    usb::last = t;
    ++usb::packets;
    mm::Frame packet[49];
    unsigned n = usb::track.pull(packet, usb::finished, channels == 2);
#ifdef R02_BENCH
    auto data = reinterpret_cast<uint8_t *>(packet);
#else
    int16_t stereo[98];
    for (unsigned i = 0; i < n; ++i) {
        stereo[2 * i] = packet[i].dry;
        stereo[2 * i + 1] = packet[i].wet;
    }
    auto data = reinterpret_cast<uint8_t *>(stereo);
#endif
    const auto size = n * channels * 2;
    if (tud_audio_write(data, uint16_t(size)) != size)
        ++usb::bad;
    return true;
}
}
