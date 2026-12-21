#pragma once
#include "tusb.h"
#if R101_HOST || R101_SPEAKER || CFG_TUH_ENABLED
#error "R105 is native USB only"
#endif
namespace r96 {
// No host or auxiliary GPIO backend linked into the R95 profile. Keep the
// R96 event FIFO, per-interface generations, Panic and native cable mapping.
struct DeviceBus {
  bool device() {
    tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    return tusb_init(0, &dev);
  }
  bool pio() { return false; }
  void serviceDevice() { tud_task_ext(0, false); }
  void serviceHost() {}
  void flush(Byte) {}
};
inline DeviceBus bus;
inline Host<DeviceBus> host(bus);
inline void poll() {
  host.poll();
  if (tud_mounted()) {
    Packet packet;
    for (unsigned n = 0; n < 16 && tud_midi_packet_read(packet.data()); ++n)
      host.receive(host.session(Origin::Pc), packet, time_us_32());
  } else
    host.detach(host.session(Origin::Pc));
}
inline void report() {
  const auto &c = host.count[slot(Origin::Pc)];
  char line[180];
  snprintf(line, sizeof line,
           "PIO=0 pc=%u rx=%u,%u,%u,%u drops=%u stale=%u rejected=%u\r\n",
           unsigned(host.session(Origin::Pc)), unsigned(c.rx[0]),
           unsigned(c.rx[1]), unsigned(c.rx[2]), unsigned(c.rx[3]),
           unsigned(c.drops), unsigned(host.stale.load()),
           unsigned(host.rejected));
  tud_cdc_write_str(line);
}
} // namespace r96
