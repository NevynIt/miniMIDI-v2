#pragma once
#include "labs/usb-descriptors/r102/phrase.hpp"
namespace traffic {
static unsigned idx = 255, count, lights, miss, next, seq;
static bool active;
static duet::Keys keys;
extern "C" void tuh_midi_mount_cb(uint8_t i, const tuh_midi_mount_cb_t *it) {
  uint16_t vid, pid;
  tuh_bus_info_t bus{};
  if (tuh_bus_info_get(it->daddr, &bus) && bus.hub_port == 3 &&
      bus.rhport == 1 && tuh_vid_pid_get(it->daddr, &vid, &pid) &&
      vid == 0xf00d && pid == 0x96 && it->rx_cable_count == 2 &&
      it->tx_cable_count == 2)
    idx = i;
}
extern "C" void tuh_midi_umount_cb(uint8_t i) {
  if (idx == i) {
    idx = 255;
    if (active)
      aborting = true;
  }
}
extern "C" void tuh_midi_rx_cb(uint8_t i, uint32_t) {
  duet::Packet p;
  while (tuh_midi_packet_read(i, p.data())) {
    if (!active || idx != i)
      continue;
    keys.apply(p);
    if (p != duet::bar[count % duet::beats].p ||
        !tuh_midi_packet_write(i, duet::response(count, p).data()))
      miss++;
    count++;
  }
  if (active && i == idx)
    tuh_midi_write_flush(i);
}
static void service() {
  if (!active || idx == 255)
    return;
  unsigned t = time_us_32();
  if (int32_t(t - next) < 0)
    return;
  next = t + 1000;
  for (unsigned i = 0; i < 8; i++) {
    if (!tuh_midi_packet_write(idx, duet::light(seq % 55, seq / 55).data())) {
      miss++;
      break;
    }
    ++seq;
    ++lights;
    if (!(seq % 55)) {
      next = t + 14000;
      break;
    }
  }
  tuh_midi_write_flush(idx);
}
static bool arm() {
  if (idx == 255)
    return false;
  count = lights = miss = seq = 0;
  keys = {};
  say("ARM");
  unsigned t = ms();
  while (ms() - t < 1500 && disk.poll()) {
    if (tud_cdc_available() && tud_cdc_read_char() == 'G') {
      active = true;
      next = time_us_32();
      return true;
    }
  }
  return false;
}
static void stop() {
  auto end = ms() + 20;
  while (seq % 55 && ms() < end && disk.poll()) {
  }
  active = false;
  end = ms() + 25;
  while (ms() < end && disk.poll()) {
  }
  say("HUB events=%u lamps=%u misses=%u held=%u pedal=%u pad=%u", count, lights,
      miss, keys.held, keys.pedal, keys.pad);
}
} // namespace traffic
