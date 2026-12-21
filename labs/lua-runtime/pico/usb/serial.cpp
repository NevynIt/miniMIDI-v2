// Serial-only USB personality of the shared console firmware.
#include "../adapter.hpp"
#include "../operator_line.hpp"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "tusb.h"
#include <cstring>

namespace {
lab::OperatorLine native;
constexpr tusb_desc_device_t device{sizeof(tusb_desc_device_t),
                                    TUSB_DESC_DEVICE,
                                    0x0200,
                                    TUSB_CLASS_MISC,
                                    MISC_SUBCLASS_COMMON,
                                    MISC_PROTOCOL_IAD,
                                    CFG_TUD_ENDPOINT0_SIZE,
                                    0xcafe,
                                    0x4043,
                                    0x0100,
                                    1,
                                    2,
                                    3,
                                    1};
constexpr uint8_t config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(0, 0, 0x81, 8, 0x02, 0x82, 64)};
void detach() {
  native.reset();
  lab::disconnect();
}
} // namespace
extern "C" {
uint8_t const *tud_descriptor_device_cb() {
  return reinterpret_cast<const uint8_t *>(&device);
}
uint8_t const *tud_descriptor_configuration_cb(uint8_t) {
  return config;
}
uint16_t const *tud_descriptor_string_cb(uint8_t id, uint16_t) {
  static uint16_t desc[32];
  if (id == 0) {
    desc[0] = 0x0304;
    desc[1] = 0x0409;
    return desc;
  }
  if (id > 3) return nullptr;
  char uid[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
  if (id == 3) pico_get_unique_board_id_string(uid, sizeof uid);
  const char *text = id == 1 ? "miniMIDI" : id == 2 ? "miniMIDI Lua Console" : uid;
  size_t n = strlen(text);
  desc[0] = 0x0302 + 2 * n;
  for (size_t i = 0; i < n; ++i)
    desc[i + 1] = text[i];
  return desc;
}
void tud_cdc_line_state_cb(uint8_t, bool dtr, bool) {
  if (!dtr) {
    detach();
    tud_cdc_read_flush();
    tud_cdc_write_clear();
  }
}
void tud_umount_cb() {
  detach();
}
}
int main() {
  lab::init();
  tusb_init();
  for (;;) {
    if (tud_task_event_ready()) tud_task_ext(0, false);
    bool connected = tud_cdc_connected();
    if (connected) {
      for (int i = 0; i < 64 && tud_cdc_available(); ++i) {
        char c = char(tud_cdc_read_char());
        if (!native.consume(c, c == '!' && lab::lineStart(), [](const char *command) {
              if (!lab::special(command)) tud_cdc_write_str("ERR unknown operator command\n");
            }))
          lab::input(c);
      }
    }
    lab::poll(connected);
    sleep_us(100);
  }
}
