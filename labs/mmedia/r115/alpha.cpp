// MIT · R115. Feed the R101 digital owner through its PC session in memory.
// One new WebAssembly instance per take. No USB, clocks or hardware drivers.
#include "r101/player.hpp"

namespace {
struct Bus {
  bool device() { return true; }
  bool pio() { return false; }
  void serviceDevice() {}
  void serviceHost() {}
  bool write(unsigned, r96::Packet) { return false; }
  void flush(unsigned) {}
} bus;
r96::Host<Bus> host{bus};
r101::Digital port;
r97::Speaker<r101::Digital> sink{port};
r101::Ingress<r101::Digital> ingress{sink};
r101::Player<r101::Digital> player{sink};
uint32_t token, us;
int16_t block[r101::block * 2];
} // namespace

extern "C" int prepare() {
  host.observe = [](const r96::Event &e) { return ingress.observe(e); };
  host.disconnected = [](r96::Origin o) { ingress.disconnect(o); };
  if (!host.begin(false))
    return 0;
  host.poll();
  player.init();
  token = host.pc();
  return token && player.bank;
}
extern "C" int message(unsigned status, unsigned key, unsigned value) {
  // Native PC cable 2 is Keys. The status includes the musical channel.
  if ((status != 0x92 && status != 0x82 && status != 0xb2) || key > 127 ||
      value > 127)
    return 0;
  using r96::Byte;
  return host.receive(
      token, {Byte(0x20 | (status >> 4)), Byte(status), Byte(key), Byte(value)},
      us);
}
extern "C" int16_t *tick() {
  player.drain(host);
  player.render(block);
  us += 1000;
  return block;
}
extern "C" unsigned strikes() { return player.p.m.attacks.hits[1]; }
extern "C" unsigned dropped() { return player.p.m.drops + player.rejected; }

#ifndef __wasm__
// Native reference for the exact MIDI bytes delivered to the browser port.
#include <cstdio>
int main() {
  if (!prepare())
    return 1;
  unsigned index = 0, ms = 0, status, key, value;
  for (int i = 0; i < 14; ++i) {
    if (std::scanf("%u%u%u%u", &ms, &status, &key, &value) != 4 || ms < index ||
        ms >= 2000)
      return 2;
    while (index < ms) {
      if (std::fwrite(tick(), 2, 96, stdout) != 96)
        return 3;
      ++index;
    }
    if (!message(status, key, value))
      return 4;
  }
  while (index++ < 2000)
    if (std::fwrite(tick(), 2, 96, stdout) != 96)
      return 5;
  return dropped() || strikes() != 6;
}
#endif
