#include "pico/unique_id.h"
#include "tusb.h"

// TinyUSB example VID/PID convention for a lab-only CDC + MIDI composite.
static const tusb_desc_device_t device = {.bLength = sizeof(tusb_desc_device_t),
                                          .bDescriptorType = TUSB_DESC_DEVICE,
                                          .bcdUSB = 0x0200,
                                          .bDeviceClass = TUSB_CLASS_MISC,
                                          .bDeviceSubClass = 2,
                                          .bDeviceProtocol = 1,
                                          .bMaxPacketSize0 = 64,
                                          .idVendor = 0xcafe,
                                          .idProduct = 0x4009,
                                          .bcdDevice = 0x0100,
                                          .iManufacturer = 1,
                                          .iProduct = 2,
                                          .iSerialNumber = 3,
                                          .bNumConfigurations = 1};
static const uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(
        1, 4, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN + TUD_MIDI_DESC_LEN, 0,
        100),
    TUD_CDC_DESCRIPTOR(0, 4, 0x81, 8, 2, 0x82, 64),
    TUD_MIDI_DESCRIPTOR(2, 5, 3, 0x83, 64)};
const uint8_t *tud_descriptor_device_cb(void) {
  return (const uint8_t *)&device;
}
const uint8_t *tud_descriptor_configuration_cb(uint8_t index) {
  return index ? NULL : config;
}
const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t lang) {
  (void)lang;
  static uint16_t desc[32];
  static char serial[17];
  const char *const strings[] = {"", "miniMIDI Labs", "miniMIDI PiZero",
                                 "", "Recovery",      "Pocket Reed"};
  if (index >= 6)
    return NULL;
  unsigned n = 1;
  if (index == 0)
    desc[1] = 0x0409;
  else {
    if (index == 3 && !serial[0])
      pico_get_unique_board_id_string(serial, sizeof serial);
    const char *text = index == 3 ? serial : strings[index];
    n = strlen(text);
    for (unsigned j = 0; j < n; j++)
      desc[j + 1] = text[j];
  }
  desc[0] = (TUSB_DESC_STRING << 8) | (2 * n + 2);
  return desc;
}
