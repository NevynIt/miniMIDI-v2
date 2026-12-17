// Wall time of a 1 ms service call on this host. No claims about board deadlines.
#include "grooves.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace mini;
namespace {
Frame frame;
uint64_t deliveryLag, countLate;
uint32_t checksum;
Sequencer music({nullptr, [](void *, const Output &o) {
                   if (o.frame < frame) {
                     deliveryLag = std::max(deliveryLag, frame - o.frame);
                     ++countLate;
                   }
                   checksum = checksum * 31 + unsigned(o.frame) + o.midi.a * 7 + o.midi.status;
                 }});
void measure(const char *label, int profile) {
  using Timer = std::chrono::steady_clock;
  demo::load(music, profile == 1 ? 0 : 1);
  deliveryLag = countLate = checksum = 0;
  if (profile == 1) {
    // Full pool, 64 sixteenths, three simultaneous keys in each of eight lanes.
    for (int t = 0; t < tracks; t++) {
      Pattern p;
      p.length = bar * 4;
      p.curve.enabled = true;
      p.curve.channel = t;
      music.pattern({t, 0}, p);
      for (int i = 0; i < 64; i++)
        for (int k = 0; k < 3; k++)
          music.add({t, 0}, {step * i, step * 2, Midi::note(36 + t + 3 * k, 100, t)});
    }
    music.tempo(200000);
  }
  music.play();
  std::vector<double> cost;
  int over = 0;
  for (int n = 0; n < 60000; ++n) {
    auto before = music.transport().frame;
    int delay = profile == 2 && n == 10000 ? 120 : 0;
    frame = before + delay * 48;
    auto start = Timer::now();
    music.advance((delay + 1) * 48);
    auto end = Timer::now();
    double us = std::chrono::duration<double, std::micro>(end - start).count();
    over += us > 1000;
    cost.push_back(us);
  }
  std::sort(cost.begin(), cost.end());
  auto a = music.stats();
  printf("%s: %u rows, %u events, peak burst %u / tails %u / notes %u, overflow %u, p50 %.3f p99 %.3f "
         "max %.3f us, >1ms %d, simulated late %llu (max %llu frames), checksum %08x\n",
         label, a.peakRows, a.emitted, a.peakBurst, a.peakQueue, a.peakVoices, a.overflow,
         cost[cost.size() / 2], cost[cost.size() * 99 / 100], cost.back(), over,
         (unsigned long long)countLate, (unsigned long long)deliveryLag, checksum);
  if (a.overflow || (profile == 2) != (countLate > 0)) std::exit(2);
}
} // namespace
int main() {
  printf("Engine %zu bytes, item %zu bytes, 60,000 calls per score\n", sizeof(music),
         sizeof(detail::Item));
  measure("After Hours", 0);
  measure("Dense", 1);
  measure("After Hours + 120 ms stall", 2);
}
