#pragma once
#include <atomic>
#include <stdint.h>

// Live test link only. One USB producer sees PANIC even on queue overflow.
// Old music and PCM cannot cross the stop boundary or release the latch.
struct StopGate {
  std::atomic<uint32_t> generation{}, playing{};
  bool shift = false;
  void stop() { generation.fetch_add(1); }
  bool intercept(uint8_t source, uint8_t status, uint8_t key,
                 uint8_t velocity) {
    if (source != 1)
      return false;
    const auto cmd = status & 0xf0;
    if (cmd != 0x90 && cmd != 0x80)
      return false;
    bool on = cmd == 0x90 && velocity;
    if (key == 98)
      shift = on;
    if (key != 81 || !shift || !on)
      return false;
    stop();
    return true;
  }
  bool accepts(uint32_t epoch) const {
    return epoch == playing.load() && epoch == generation.load();
  }
};
