#include "pico/unique_id.h"
#include "tusb.h"
#include <cstring>
// Private bench identity. CDC and MIDI class descriptors come from the SDK's TinyUSB.
namespace {
constexpr tusb_desc_device_t device = {18,
                                       TUSB_DESC_DEVICE,
                                       0x0200,
                                       TUSB_CLASS_MISC,
                                       MISC_SUBCLASS_COMMON,
                                       MISC_PROTOCOL_IAD,
                                       64,
                                       0xcafe,
                                       0x4110,
                                       0x0100,
                                       1,
                                       2,
                                       3,
                                       1};
constexpr int length = TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MIDI_DESC_LEN;
const uint8_t config[] = {TUD_CONFIG_DESCRIPTOR(1, 4, 0, length, 0, 100),
                          TUD_CDC_DESCRIPTOR(0, 4, 0x81, 8, 2, 0x82, 64),
                          TUD_MIDI_DESCRIPTOR(2, 5, 3, 0x83, 64)};
static_assert(sizeof(config) == length);
} // namespace
extern "C" const uint8_t *tud_descriptor_device_cb() {
  return reinterpret_cast<const uint8_t *>(&device);
}
extern "C" const uint8_t *tud_descriptor_configuration_cb(uint8_t) {
  return config;
}
extern "C" const uint16_t *tud_descriptor_string_cb(uint8_t i, uint16_t) {
  static uint16_t buf[40];
  char serial[PICO_UNIQUE_BOARD_ID_SIZE_BYTES * 2 + 1];
  const char *text[] = {"", "miniMIDI", "Sequencer", "", "Jam controls", "Sequencer MIDI"};
  if (i >= 6) return nullptr;
  if (i == 0) {
    buf[0] = 0x304;
    buf[1] = 0x409;
    return buf;
  }
  if (i == 3) {
    pico_get_unique_board_id_string(serial, sizeof serial);
    text[i] = serial;
  }
  unsigned n = strlen(text[i]);
  for (unsigned k = 0; k < n; k++)
    buf[k + 1] = text[i][k];
  buf[0] = 0x300u + 2 + 2 * n;
  return buf;
}
