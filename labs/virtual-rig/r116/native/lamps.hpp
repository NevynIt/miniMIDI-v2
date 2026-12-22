// R116 optional native lamp reply for the R105+M1 integration. One producer
// (music), one consumer (USB), no device-specific types or hardware calls.
#pragma once
#include "player.hpp"
#include <atomic>

namespace r116 {
class Lamps {
  enum Phase : unsigned { idle, requested, ready };
  std::atomic<unsigned> phase{idle};
  r96::Packet packets[56]{};
  unsigned owner{}, deadline{}, sent{}; // USB core
  unsigned captured{};                  // music core

public:
  // Native Panel 1, CC119 with a nonzero request tag. No APC button or
  // encoder uses it. Consume before ingress so it cannot change the edit
  // revision, acquire a panel lease, enter a sequencer or touch the clock.
  bool accept(const r96::Packet &packet, unsigned lease, uint32_t us) {
    if (packet[0] != 0x1b || packet[1] != 0xb0 || packet[2] != 119 ||
        !packet[3] || packet[3] > 127)
      return false;
    if (r96::attached(lease) && phase.load(std::memory_order_acquire) == idle) {
      deadline = us + 180000;
      owner = lease;
      sent = 0;
      packets[0] = packet;
      phase.store(requested, std::memory_order_release);
    }
    return true;
  }
  // At most five lamp calculations on a render boundary. The 11 reads
  // of five lamps form a repaint, not an instantaneous song snapshot.
  void capture(const live::Panel &panel) {
    if (phase.load(std::memory_order_acquire) != requested)
      return;
    for (unsigned i = 0; i < 5; i++, captured++)
      packets[1 + captured] = live::panelPacket(captured, panel.lamp(captured));
    if (captured == 55) {
      captured = 0;
      phase.store(ready, std::memory_order_release);
    }
  }
  // USB poll never waits on the music owner, a missing port or a full FIFO.
  template <class Send> void pump(unsigned lease, uint32_t us, Send send) {
    if (phase.load(std::memory_order_acquire) != ready)
      return;
    if (lease == owner && int32_t(us - deadline) < 0) {
      for (unsigned i = 0; i < 4; i++) {
        if (!send(packets[sent]))
          return;
        if (++sent == 56)
          break;
      }
      if (sent < 56)
        return;
    }
    phase.store(idle, std::memory_order_release);
  }
};
inline Lamps lamps;
} // namespace r116
