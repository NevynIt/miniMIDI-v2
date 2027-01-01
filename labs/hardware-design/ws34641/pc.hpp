#pragma once
#include "bridge.hpp"
#include "pico/unique_id.h"
#include "pio_usb.h"

#if PICO_RP2040
constexpr bool piZero = true;
#else
constexpr bool piZero = false;
#endif

// R163 multi-jack descriptor. Cable 0 carries the rack. Each host interface
// has its own bidirectional thru cable, even if it shares a hub with a DAC.
static_assert(CFG_TUH_MIDI == 7);
#define RACK_JACKS(F) F(1), F(2), F(3), F(4), F(5), F(6), F(7), F(8)
#define RACK_MIDI(itf)                                                         \
  TUD_MIDI_DESC_HEAD(itf, 0, 8), RACK_JACKS(TUD_MIDI_DESC_JACK),               \
      TUD_MIDI_DESC_EP(3, 64, 8), RACK_JACKS(TUD_MIDI_JACKID_IN_EMB),          \
      TUD_MIDI_DESC_EP(0x83, 64, 8), RACK_JACKS(TUD_MIDI_JACKID_OUT_EMB)
constexpr unsigned midiBytes = TUD_MIDI_DESC_HEAD_LEN +
                               8 * TUD_MIDI_DESC_JACK_LEN +
                               2 * TUD_MIDI_DESC_EP_LEN(8);

#if PICO_RP2040 && !PICO_NO_FLASH
#include "capture.hpp"
#else
// WS34641 uses CDC and optional MIDI on the PC-facing port.
extern "C" const uint8_t *tud_descriptor_configuration_cb(uint8_t) {
  static const uint8_t cfg[] = {
      TUD_CONFIG_DESCRIPTOR(1, 2, 0, 9 + TUD_CDC_DESC_LEN, 0, 100),
      TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64)};
  static const uint8_t composite[] = {
      TUD_CONFIG_DESCRIPTOR(1, 4, 0, 9 + TUD_CDC_DESC_LEN + midiBytes, 0, 100),
      TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 2, 0x82, 64), RACK_MIDI(2)};
  return bridge::mode ? composite : cfg;
}
#endif
extern "C" const uint8_t *tud_descriptor_device_cb() {
  static const uint8_t d[] = {18,
                              1,
                              0,
                              2,
                              0xef,
                              2,
                              1,
                              64,
                              0x0d,
                              0xf0,
                              PICO_NO_FLASH ? 0x7f
                              : piZero      ? 0x7c
                                            : 0x77,
                              0x01,
                              0,
                              2,
                              1,
                              2,
                              3,
                              1};
  // Separate lab identity keeps the CDC-only driver association intact.
  static const uint8_t composite[] = {
      18,   1, 0, 2, 0xef, 2, 1, 64, 0x0d, 0xf0, piZero ? 0x7d : 0x7e,
      0x01, 0, 2, 1, 2,    3, 1};
#ifdef MM_NATIVE_ONLY
  static const uint8_t native[] = {18,   1,    0, 2, 0xef, 2, 1, 64, 0x0d,
                                   0xf0, 0x80, 1, 0, 2,    1, 2, 3,  1};
  return native;
#else
  return (piZero && !PICO_NO_FLASH) || bridge::mode ? composite : d;
#endif
}
extern "C" const uint16_t *tud_descriptor_string_cb(uint8_t i, uint16_t) {
  static uint16_t out[32];
  if (i >= 4)
    return nullptr;
  char uid[17];
  pico_get_unique_board_id_string(uid, sizeof uid);
  const char *names[] = {"", "miniMIDI Labs",
                         PICO_NO_FLASH ? "miniMIDI PiZero RAM check"
                         : piZero      ? "miniMIDI RP2040-PiZero"
                                       : "miniMIDI Rack WS34641",
                         uid};
#ifdef MM_NATIVE_ONLY
  names[2] = "miniMIDI RP2040 USB";
#endif
  auto n = i ? strlen(names[i]) : 1;
  if (!i)
    out[1] = 0x409;
  else
    for (unsigned k = 0; k < n; ++k)
      out[k + 1] = names[i][k];
  out[0] = 0x302 + 2 * n;
  return out;
}
#ifndef WS_PIO_HOST
// The PIO DCD does not provide SOF callbacks. CDC and MIDI use bulk transfers
// only.
extern "C" void dcd_sof_enable(uint8_t, bool) {}
#endif
