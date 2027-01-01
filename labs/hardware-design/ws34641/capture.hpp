#pragma once
// Capture half of stack-boot R163. One read-only 48 kHz stereo stream.
// Keep the full-speed 192-byte packet and separate CDC monitor independent.
#define PIZERO_CAPTURE                                                         \
  TUD_AUDIO20_DESC_IAD(0, 2, 0), TUD_AUDIO20_DESC_STD_AC(0, 0, 0),             \
      TUD_AUDIO20_DESC_CS_AC(0x0200, 0x0a, 37, 0),                             \
      TUD_AUDIO20_DESC_CLK_SRC(1, 5, 5, 0, 0),                                 \
      TUD_AUDIO20_DESC_INPUT_TERM(4, 0x0603, 0, 1, 2, 3, 0, 0, 0),             \
      TUD_AUDIO20_DESC_OUTPUT_TERM(5, 0x0101, 0, 4, 1, 0, 0),                  \
      TUD_AUDIO20_DESC_STD_AS_INT(1, 0, 0, 0),                                 \
      TUD_AUDIO20_DESC_STD_AS_INT(1, 1, 1, 0),                                 \
      TUD_AUDIO20_DESC_CS_AS_INT(5, 0, 1, 1, 2, 3, 0),                         \
      TUD_AUDIO20_DESC_TYPE_I_FORMAT(2, 16),                                   \
      TUD_AUDIO20_DESC_STD_AS_ISO_EP(0x84, 13, 192, 1),                        \
      TUD_AUDIO20_DESC_CS_AS_ISO_EP(0, 0, 0, 0),                               \
      TUD_CDC_DESCRIPTOR(2, 0, 0x81, 8, 2, 0x82, 64)

extern "C" const uint8_t *tud_descriptor_configuration_cb(uint8_t) {
  static constexpr uint8_t body[] = {PIZERO_CAPTURE};
  static const uint8_t cfg[] = {
      TUD_CONFIG_DESCRIPTOR(1, 4, 0, 9 + sizeof body, 0, 100), PIZERO_CAPTURE};
  static const uint8_t composite[] = {
      TUD_CONFIG_DESCRIPTOR(1, 6, 0, 9 + sizeof body + midiBytes, 0, 100),
      PIZERO_CAPTURE, RACK_MIDI(4)};
  // Reserve the MIDI descriptors across RAM changes. The rack controls routing.
  (void)cfg;
  return composite;
}
#undef PIZERO_CAPTURE
extern "C" bool tud_audio_get_req_entity_cb(uint8_t port,
                                            const tusb_control_request_t *r) {
  if (r->wIndex != 0x100)
    return false;
  uint8_t range[] = {1, 0, 128, 187, 0, 0, 128, 187, 0, 0, 0, 0, 0, 0};
  if (r->wValue == 0x100 && r->bRequest == 2)
    return tud_audio_buffer_and_schedule_control_xfer(port, r, range,
                                                      sizeof range);
  if (r->wValue == 0x100 && r->bRequest == 1)
    return tud_audio_buffer_and_schedule_control_xfer(port, r, range + 2, 4);
  return r->wValue == 0x200 && r->bRequest == 1 &&
         tud_audio_buffer_and_schedule_control_xfer(port, r, range, 1);
}

static bool capturing;
extern "C" bool tud_audio_set_itf_cb(uint8_t, const tusb_control_request_t *r) {
  if (r->wIndex != 1 || r->wValue > 1)
    return false;
  capturing = r->wValue == 1;
  return true;
}
extern "C" bool tud_audio_set_itf_close_ep_cb(uint8_t,
                                              const tusb_control_request_t *) {
  capturing = false;
  return true;
}
extern "C" void tud_umount_cb() { capturing = false; }

extern "C" __attribute__((noinline)) void capturePC(const int16_t *pcm) {
  static const int16_t silence[96]{};
  if (!capturing || !tud_audio_mounted() || tud_suspended())
    return;
  auto *fifo = tud_audio_get_ep_in_ff();
  if (fifo && tu_fifo_remaining(fifo) >= sizeof silence)
    tud_audio_write(pcm ? pcm : silence, sizeof silence);
}
