#include "hardware/watchdog.h"
#include "panel.hpp"
#include "pico/stdlib.h"
#include "tusb.h"

namespace {
UsbPanel panel;
constexpr uint8_t absent = 255;
uint8_t mk2 = absent, synth = absent, notes[128];
uint16_t lamps[55];
void serviceMidi() {
  if (mk2 != absent) {
    for (int i = 0; i < 55; ++i) {
      auto data = panel.packet(i);
      uint16_t value = data[1] * 256 + data[3];
      if (lamps[i] == value)
        continue;
      if (!tuh_midi_packet_write(mk2, data.data()))
        break;
      lamps[i] = value;
    }
    tuh_midi_write_flush(mk2);
  }
  if (synth == absent)
    return;
  // Send releases first. A full endpoint retries the same edge on the next
  // tick.
  for (int on = 0; on <= 1; ++on)
    for (int n = 0; n < 128; ++n) {
      uint8_t next = panel.legacy || mk2 == absent ? 0 : panel.destinations[n];
      if (next == notes[n])
        continue;
      for (int c = 0; c < 8; ++c) {
        int bit = 1 << c;
        if (!((next ^ notes[n]) & bit) || bool(next & bit) != bool(on))
          continue;
        uint8_t p[4] = {uint8_t(8 + on), uint8_t((on ? 0x90 : 0x80) + c),
                        uint8_t(n), uint8_t(on ? panel.velocity[n] : 0)};
        if (!tuh_midi_packet_write(synth, p)) {
          tuh_midi_write_flush(synth);
          return;
        }
        notes[n] ^= bit;
      }
    }
  tuh_midi_write_flush(synth);
}
} // namespace
extern "C" {
void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *it) {
  uint16_t vid, pid;
  if (!tuh_vid_pid_get(it->daddr, &vid, &pid))
    return;
  if (vid == 0x09e8 && pid == 0x004e) {
    if (mk2 == absent && it->rx_cable_count >= 2 && it->tx_cable_count >= 2) {
      mk2 = idx;
      for (auto &lamp : lamps)
        lamp = 0;
    }
  } else if (synth == absent && it->tx_cable_count) {
    synth = idx;
    for (auto &n : notes)
      n = 0;
  }
}
void tuh_midi_umount_cb(uint8_t idx) {
  if (idx == mk2) {
    mk2 = absent;
    panel.release();
  }
  if (idx == synth)
    synth = absent;
}
void tuh_midi_rx_cb(uint8_t idx, uint32_t) {
  uint8_t packet[4];
  while (tuh_midi_packet_read(idx, packet))
    if (idx == mk2)
      panel.event(packet[0] >> 4, packet[1], packet[2], packet[3]);
}
}
int main() {
  watchdog_enable(4000, true);
  panel.init();
  tusb_rhport_init_t host{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
  if (!tusb_init(0, &host))
    return 1;
  int16_t pcm[128];
  uint32_t due = time_us_32();
  unsigned phase = 0;
  for (;;) {
    watchdog_update();
    tuh_task_ext(0, false);
    int32_t late = int32_t(time_us_32() - due);
    if (late < 0)
      continue;
    if (late > 4000)
      due = time_us_32();
    due += 1333 + (++phase % 3 == 0);
    panel.render(pcm);
    serviceMidi();
  }
}
