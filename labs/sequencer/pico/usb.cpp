// Descriptor, alternate-setting and clock handling adapted from the sibling
// USB Descriptors lab's firmware/device.cpp. The sole music source is the Pico.
#define MM_INCLUDE_DESCRIPTORS
#include "hardware/structs/usb.h"
#include "hardware/structs/usb_dpram.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "profile.h"
#include "tusb.h"
#include "usb.hpp"

extern void pico_drive_mount();
namespace train {
mm::Ring<Stereo> capture;
uint32_t under;
} // namespace train
namespace {
mm::Clock tx_clock, rx_clock;
bool capture_armed, primed;
static_assert(MM_CHANNELS == 2 && MM_MAX_PACKET == 49 * sizeof(train::Stereo));
} // namespace
extern "C" {
uint8_t const *tud_descriptor_device_cb() {
  return device_bytes;
}
uint8_t const *tud_descriptor_configuration_cb(uint8_t) {
  return desc_fs_configuration;
}
uint16_t const *tud_descriptor_string_cb(uint8_t id, uint16_t) {
  static uint16_t chars[32];
  if (id >= sizeof(string_desc_arr) / sizeof(*string_desc_arr)) return nullptr;
  char serial[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
  size_t n = 1;
  if (!id)
    chars[1] = 0x409;
  else {
    const char *s = string_desc_arr[id];
    if (id == 3) {
      pico_get_unique_board_id_string(serial, sizeof serial);
      s = serial;
    }
    n = strlen(s);
    for (size_t i = 0; i < n; ++i)
      chars[i + 1] = s[i];
  }
  chars[0] = (3 << 8) | (n * 2 + 2);
  return chars;
}
bool tud_audio_get_req_entity_cb(uint8_t port, tusb_control_request_t const *req) {
  if ((req->wIndex >> 8) != MM_CLOCK) return false;
  uint32_t rate = 48000;
  uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0}, valid = 1;
  if (req->wValue == 0x100 && req->bRequest == 1)
    return tud_audio_buffer_and_schedule_control_xfer(port, req, &rate, 4);
  if (req->wValue == 0x100 && req->bRequest == 2)
    return tud_audio_buffer_and_schedule_control_xfer(port, req, range, 14);
  if (req->wValue == 0x200 && req->bRequest == 1)
    return tud_audio_buffer_and_schedule_control_xfer(port, req, &valid, 1);
  return false;
}
void tud_audio_feedback_params_cb(uint8_t, uint8_t, audio_feedback_params_t *params) {
  params->sample_freq = 48000;
  params->method = AUDIO_FEEDBACK_METHOD_DISABLED;
}
bool tud_audio_set_itf_close_EP_cb(uint8_t, tusb_control_request_t const *req) {
  // TinyUSB 86ad6e56 allocates RP2040 ISO endpoints once. Alternate 0
  // skips dcd_edpt_close, leaving AVAIL set on the last queued packet.
  // The host has stopped polling. Disarm the matching direction(s) only.
  uint32_t mask = save_and_disable_interrupts();
  if (req->wIndex == MM_CAPTURE) {
    capture_armed = false;
    usb_dpram->ep_ctrl[0].in = 0;
    usb_dpram->ep_buf_ctrl[1].in = 0;
  } else {
    usb_dpram->ep_ctrl[1].out = 0;
    usb_dpram->ep_ctrl[1].in = 0;
    usb_dpram->ep_buf_ctrl[2].out = 0;
    usb_dpram->ep_buf_ctrl[2].in = 0;
  }
  restore_interrupts(mask);
  return true;
}
bool tud_audio_set_itf_cb(uint8_t, tusb_control_request_t const *req) {
  if (!req->wValue) return true;
  if (req->wIndex == MM_CAPTURE) {
    tx_clock = {};
    primed = false;
    capture_armed = true;
  } else if (req->wIndex == MM_PLAYBACK) {
    rx_clock = {};
    tud_audio_fb_set(48 << 16);
  }
  return true;
}
// The reciprocal host playback stream is drained. Never feed audio back to itself.
bool tud_audio_rx_done_post_read_cb(uint8_t, uint16_t n, uint8_t, uint8_t, uint8_t) {
  train::Stereo packet[49];
  auto bytes = tud_audio_read(packet, std::min<unsigned>(sizeof packet, n));
  if (bytes) tud_audio_fb_set(rx_clock.feedback(time_us_32(), bytes / sizeof(train::Stereo)));
  return true;
}
bool tud_audio_tx_done_pre_load_cb(uint8_t, uint8_t, uint8_t, uint8_t) {
  train::Stereo packet[49]{};
  if (capture_armed) {
    train::capture.discard();
    capture_armed = false;
  }
  const auto count = tx_clock.capture_count(time_us_32());
  if (!primed && train::capture.size() >= 4 * 48) primed = true;
  if (primed && !train::capture.pop(packet, count)) {
    primed = false;
    ++train::under;
  }
  const unsigned bytes = count * sizeof(train::Stereo);
  return tud_audio_write(reinterpret_cast<uint8_t *>(packet), bytes) == bytes;
}
void tud_mount_cb() {
  pico_drive_mount();
}
}
