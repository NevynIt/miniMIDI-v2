#include "p85.hpp"
#include <chrono>
#include <cstdio>
using namespace p85;
using Clock = std::chrono::steady_clock;

struct Counter {
  unsigned events = 0;
  static void count(void *ctx, const Event &) { ++static_cast<Counter *>(ctx)->events; }
};
int main() {
  Counter c;
  Surface w(48000, Counter::count, &c);
  Profile p;
  p.scene.parts[1].arp = 1;
  p.lights = 1;
  w.attach(0, p);
  for (unsigned n = 60; n <= 72; n += 4)
    w.input(0, 144, n, 95);
  for (int i = 0; i < 5; i++) {
    w.control(0, {Action::Beat, i}, true);
    w.control(0, {Action::Beat, i}, false);
  }
  constexpr int blocks = 60000;
  int maxEvents = 0;
  unsigned check = 0;
  auto start = Clock::now();
  for (int i = 0; i < blocks; ++i) {
    c.events = 0;
    w.advance(i * 48);
    if (i % 16 == 0)
      for (int n = 21; n <= 108; ++n)
        check += w.key(n).rgb;
    if (c.events > unsigned(maxEvents))
      maxEvents = c.events;
  }
  auto end = Clock::now();
  std::printf("Host workload: 60 s / 1 ms blocks, 4 keys, 5 loops, 3750 strip polls: %.3f ms "
              "total; max %d events/block, checksum %u\n",
              std::chrono::duration<double, std::milli>(end - start).count(), maxEvents, check);
}
