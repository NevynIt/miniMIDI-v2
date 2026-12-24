volatile Iso iso;
#include "scheduler.hpp"
extern "C" int audio_iso(uint8_t, uint8_t, uint8_t *, unsigned, uint32_t);
extern "C" void dcd_sof_enable(uint8_t, bool) {}
static AudioQueue queue177;
void publish(unsigned k, const int16_t *s) { queue177.push(k, s); }
#include "hardware/structs/usb.h"
extern "C" void ws_slot() {
  if (!iso.mode)
    return;
  irq_set_enabled(USBCTRL_IRQ, false);
  queue177.run(usb_hw->sof_rd & 2047, [](int16_t *data) {
    return audio_iso(iso.addr, 3, (uint8_t *)data, 192, time_us_32() + 340);
  });
  irq_set_enabled(USBCTRL_IRQ, true);
}
