#pragma once
#include "../r103/preload.hpp"

// This rehearsal accepts the invented fixture on the model hub only. It
// cannot select an arbitrary real stick. Supply live inventory separately.
namespace usb_bank {
inline uint8_t fixtureAddress() {
  uint8_t selected = 0;
  for (uint8_t a = 1; a <= CFG_TUH_DEVICE_MAX; ++a) {
    if (!tuh_mounted(a) || !tuh_msc_mounted(a))
      continue;
    tuh_bus_info_t path{};
    uint16_t vid, pid;
    if (selected || !tuh_bus_info_get(a, &path) || path.rhport != 1 || !path.hub_addr ||
        path.hub_port != 4 || !tuh_vid_pid_get(path.hub_addr, &vid, &pid) || vid != 0x2109 ||
        pid != 0x2822 || !tuh_vid_pid_get(a, &vid, &pid) || vid != 0xf00d || pid != 0x103b)
      return 0;
    selected = a;
  }
  return selected;
}
} // namespace usb_bank
