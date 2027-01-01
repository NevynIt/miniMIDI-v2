#pragma once
#include "pico/unique_id.h"
#include "pio_usb.h"
#include "tusb.h"

// R177 roles. Native USB owns the hub. PIO0 GP12/13 is a CDC device.
extern "C" const uint8_t *tud_descriptor_configuration_cb(uint8_t) {
  static const uint8_t cfg[] = {
      TUD_CONFIG_DESCRIPTOR(1, 2, 0, 9 + TUD_CDC_DESC_LEN, 0, 100),
      TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64)};
  return cfg;
}
extern "C" const uint8_t *tud_descriptor_device_cb() {
  static const uint8_t d[] = {18,   1,    0,    2, 0xef, 2, 1, 64, 0x0d,
                              0xf0, 0x77, 0x01, 0, 2,    1, 2, 3,  1};
  return d;
}
extern "C" const uint16_t *tud_descriptor_string_cb(uint8_t i, uint16_t) {
  static uint16_t out[32];
  if (i >= 4)
    return nullptr;
  char uid[17];
  pico_get_unique_board_id_string(uid, sizeof uid);
  const char *names[] = {"", "miniMIDI Labs", "miniMIDI Rack WS34641", uid};
  auto n = i ? strlen(names[i]) : 1;
  if (!i)
    out[1] = 0x409;
  else
    for (unsigned k = 0; k < n; ++k)
      out[k + 1] = names[i][k];
  out[0] = 0x302 + 2 * n;
  return out;
}
// The PIO DCD does not provide SOF callbacks. CDC uses bulk transfers only.
extern "C" void dcd_sof_enable(uint8_t, bool) {}
