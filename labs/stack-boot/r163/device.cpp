#include "pico/unique_id.h"
#include "tusb.h"
#include <cstring>
// FS UAC2 synchronous 48 kHz stereo. No implicit feedback or firmware updater
// LUN.
#define STREAM(i, id, ep)                                                      \
  TUD_AUDIO20_DESC_STD_AS_INT(i, 0, 0, 0),                                     \
      TUD_AUDIO20_DESC_STD_AS_INT(i, 1, 1, 0),                                 \
      TUD_AUDIO20_DESC_CS_AS_INT(id, 0, 1, 1, 2, 3, 0),                        \
      TUD_AUDIO20_DESC_TYPE_I_FORMAT(2, 16),                                   \
      TUD_AUDIO20_DESC_STD_AS_ISO_EP(ep, 13, 192, 1),                          \
      TUD_AUDIO20_DESC_CS_AS_ISO_EP(0, 0, 0, 0)
#define INTERFACES                                                             \
  TUD_AUDIO20_DESC_IAD(0, 3, 0), TUD_AUDIO20_DESC_STD_AC(0, 0, 0),             \
      TUD_AUDIO20_DESC_CS_AC(0x0200, 0x0a, 66, 0),                             \
      TUD_AUDIO20_DESC_CLK_SRC(1, 5, 5, 0, 0),                                 \
      TUD_AUDIO20_DESC_INPUT_TERM(2, 0x0101, 0, 1, 2, 3, 0, 0, 0),             \
      TUD_AUDIO20_DESC_OUTPUT_TERM(3, 0x0603, 0, 2, 1, 0, 0),                  \
      TUD_AUDIO20_DESC_INPUT_TERM(4, 0x0603, 0, 1, 2, 3, 0, 0, 0),             \
      TUD_AUDIO20_DESC_OUTPUT_TERM(5, 0x0101, 0, 4, 1, 0, 0), STREAM(1, 2, 1), \
      STREAM(2, 5, 0x81), TUD_CDC_DESCRIPTOR(3, 0, 0x82, 8, 3, 0x83, 64),      \
      TUD_MIDI_DESC_HEAD(5, 0, 2), TUD_MIDI_DESC_JACK(1),                      \
      TUD_MIDI_DESC_JACK(2), TUD_MIDI_DESC_EP(4, 64, 2),                       \
      TUD_MIDI_JACKID_IN_EMB(1), TUD_MIDI_JACKID_IN_EMB(2),                    \
      TUD_MIDI_DESC_EP(0x84, 64, 2), TUD_MIDI_JACKID_OUT_EMB(1),               \
      TUD_MIDI_JACKID_OUT_EMB(2), TUD_MSC_DESCRIPTOR(7, 0, 5, 0x85, 64)
static constexpr uint8_t body[] = {INTERFACES};
static constexpr uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 8, 0, 9 + sizeof body, 0, 100), INTERFACES};
extern "C" const uint8_t *tud_descriptor_configuration_cb(uint8_t) {
  return config;
}
extern "C" const uint8_t *tud_descriptor_device_cb() {
  static const uint8_t d[] = {18,   1,    0,    2, 0xef, 2, 1, 64, 0x0d,
                              0xf0, 0x63, 0x01, 0, 1,    1, 2, 3,  1};
  return d;
}
extern "C" const uint16_t *tud_descriptor_string_cb(uint8_t i, uint16_t) {
  static uint16_t out[32];
  if (i >= 4)
    return nullptr;
  char uid[17];
  pico_get_unique_board_id_string(uid, sizeof uid);
  const char *s[] = {"", "miniMIDI Labs", "RP Ports R163", uid};
  auto n = i ? strlen(s[i]) : 1;
  if (!i)
    out[1] = 0x409;
  else
    for (unsigned k = 0; k < n; k++)
      out[k + 1] = s[i][k];
  out[0] = 0x302 + 2 * n;
  return out;
}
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
