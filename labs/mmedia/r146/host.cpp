// Native USB stays in device mode. The second connector owns PIO0 only
// after an explicit command. No storage, speaker or microphone driver.
#include "api.hpp"
#include "../r96/host.hpp"
#include "tusb.h"
#include "host/usbh_pvt.h"
#include "pio_usb.h"
#include "hardware/dma.h"
#include "pico/stdlib.h"
#include <cstdio>
#include <cstring>
namespace pi {
namespace {
struct Peripheral {
  r96::Port caps;
  uint8_t input, output, bytes, cables;
  bool apc, waiting, sending;
  alignas(4) uint8_t data[64], lamp[4];
};
Peripheral devices[CFG_TUH_DEVICE_MAX + 1]{};
bool started;
unsigned generation, failures;
uint8_t panel;
bool init() { return true; }
bool openItf(uint8_t, uint8_t addr, const tusb_desc_interface_t *desc,
             uint16_t size) {
  if (!addr || addr > CFG_TUH_DEVICE_MAX)
    return false;
  auto &d = devices[addr];
  auto buf = usbh_get_enum_buf();
  unsigned length = buf[2] + 256u * buf[3];
  if (length > CFG_TUH_ENUMERATION_BUFSIZE || !d.caps.describe(buf, length))
    return false;
  auto p = reinterpret_cast<const uint8_t *>(desc);
  bool midi = false;
  unsigned last = 0;
  bool accepted = false;
  while (size >= 2 && p[0] >= 2 && p[0] <= size) {
    if (p[1] == 4 && p[0] >= 9) {
      midi = p[5] == 1 && p[6] == 3 && p[3] == 0 && p[7] == 0;
      last = 0;
    } else if (midi && p[1] == 5 && p[0] >= 7) {
      unsigned bytes = p[4] + 256u * p[5];
      last = 0;
      if ((p[3] & 3) == 2 && bytes >= 4 && bytes <= 64 && !(bytes % 4) &&
          (p[2] & 15)) {
        auto &ep = (p[2] & 128) ? d.input : d.output;
        if (!ep &&
            tuh_edpt_open(addr,
                          reinterpret_cast<const tusb_desc_endpoint_t *>(p))) {
          ep = last = p[2];
          if (ep & 128)
            d.bytes = bytes;
          accepted = true;
        }
      }
    } else if (midi && last && p[1] == 0x25 && p[0] >= 4 && p[2] == 1 &&
               p[3] <= p[0] - 4) {
      if (last & 128)
        d.cables = p[3];
    }
    size -= p[0];
    p += p[0];
  }
  return accepted;
}
bool configure(uint8_t addr, uint8_t itf) {
  usbh_driver_set_config_complete(addr, itf);
  return true;
}
bool transfer(uint8_t addr, uint8_t ep, xfer_result_t result, uint32_t count) {
  if (!addr || addr > CFG_TUH_DEVICE_MAX)
    return false;
  auto &d = devices[addr];
  if (ep == d.input)
    d.waiting = false;
  else if (ep == d.output)
    d.sending = false;
  else
    return false;
  if (!d.caps.mounted)
    return true;
  if (result != XFER_RESULT_SUCCESS) {
    ++failures;
    d.caps.mounted = false;
    if (addr == panel)
      panel = 0;
    resetPanel(true);
    return true;
  }
  if (ep == d.input && count <= d.bytes)
    for (unsigned i = 0; i + 4 <= count; i += 4)
      incoming(d.data + i, addr == panel);
  return true;
}
void retire(uint8_t a) {
  if (!a || a > CFG_TUH_DEVICE_MAX)
    return;
  auto &d = devices[a];
  bool musical = d.input && d.caps.mounted;
  d = {};
  if (a == panel)
    panel = 0;
  if (musical) {
    ++generation;
    resetPanel(true);
  }
}
} // namespace
extern "C" const usbh_class_driver_t *usbh_app_driver_get_cb(uint8_t *count) {
  static const usbh_class_driver_t midi = {"MIDI146", init,     init,  openItf,
                                           configure, transfer, retire};
  *count = 1;
  return &midi;
}
extern "C" void tuh_mount_cb(uint8_t a) {
  if (!a || a > CFG_TUH_DEVICE_MAX)
    return;
  auto &d = devices[a];
  uint16_t vid = 0, pid = 0;
  tuh_vid_pid_get(a, &vid, &pid);
  d.caps.mounted = true;
  ++generation;
  d.apc =
      vid == 0x09e8 && pid == 0x004e && d.input && d.output && d.cables >= 2;
  if (d.apc && !panel) {
    panel = a;
    resetPanel(false);
  }
}
extern "C" void tuh_umount_cb(uint8_t a) { retire(a); }
bool hostActive() { return started; }
bool startHost() {
  if (started)
    return true;
  if (occupied() || dma_channel_is_claimed(7))
    return false;
  pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
  cfg.pin_dp = 6;
  cfg.tx_ch = 7;
  cfg.alarm_pool = alarm_pool_get_default();
  if (!cfg.alarm_pool ||
      !tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg))
    return false;
  started = tuh_init(1);
  return started;
}
void hostPoll() {
  if (!started)
    return;
  tuh_task_ext(0, false);
  for (unsigned a = 1; a <= CFG_TUH_DEVICE_MAX; a++) {
    auto &d = devices[a];
    if (d.caps.mounted && d.input && !d.waiting)
      d.waiting = usbh_edpt_xfer(a, d.input, d.data, d.bytes);
  }
}
bool hostLamp(const uint8_t *p) {
  if (!panel)
    return false;
  auto &d = devices[panel];
  if (!d.caps.mounted || d.sending || !d.output)
    return false;
  memcpy(d.lamp, p, 4);
  return d.sending = usbh_edpt_xfer(panel, d.output, d.lamp, 4);
}
bool hostCommand(const char *s) {
  if (strcmp(s, "ports"))
    return false;
  unsigned n = 0, audio = 0, midi = 0, rx = 0;
  for (auto &d : devices)
    if (d.caps.mounted) {
      ++n;
      audio += d.caps.audio;
      midi += d.caps.midi;
      rx += bool(d.input);
    }
  char out[160];
  snprintf(out, sizeof out,
           "PIO=%u mounted=%u MIDI=%u audio=%u inputs=%u mk2=%u generation=%u "
           "errors=%u\n",
           started, n, midi, audio, rx, !!panel, generation, failures);
  tud_cdc_write_str(out);
  return true;
}
} // namespace pi
