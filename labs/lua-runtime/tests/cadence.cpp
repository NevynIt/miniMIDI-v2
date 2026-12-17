// Wall-clock host simulation only. Dispatch the same six notes at the same
// times whether or not a Lua interpreter was linked. This is not USB I/O.
#include "station.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <thread>
using namespace mm;
using namespace std::chrono;
using Clock = steady_clock;
using Instant = Clock::time_point;
static double us(Instant a, Instant b) {
  return duration<double, std::micro>(b - a).count();
}
static void trial(int clients, bool active) {
  Library files;
  Station d(files);
  for (int p = 0; p < clients; p++) {
    d.line(p, "lua");
    d.take(p);
  }
  d.synth.live.select("lowpass");
  d.synth.prepare();
  // Warm the render path before measuring.
  float out[frames];
  d.synth.render(out);
  const auto zero = Clock::now();
  auto last = zero;
  double busy = 0, worstTurn = 0, worstGap = 0, lateNote = 0, reply = 0, energy = 0;
  int usb = 0, block = 0, miss = 0, lateUsb = 0, releases = 0;
  unsigned waiting = 0;
  Instant command{};
  while (usb < 1000 || block < 750) {
    auto time = Clock::now();
    auto work = us(zero, time);
    bool due = usb < 1000 && work >= usb * 1000;
    if (due) {
      double gap = us(last, time);
      last = time;
      worstGap = std::max(worstGap, gap);
      lateUsb += gap > 1800;
      if (active && usb % 40 == 0) {
        command = time;
        for (int p = 0; p < clients; p++) {
          // Do not drain port 0. Port 1 repeatedly grows and releases a table.
          d.line(p, p == 0   ? "for i=1,90 do print('probe',i) end"
                    : p == 1 ? "local t={} for i=1,400 do t[i]={i,i} end"
                             : "print('ok')");
        }
        if (clients == 3) waiting = 1;
      }
      usb++;
    }
    if (d.openMask) d.step(uint64_t(work / 1000));
    if (waiting && !d.running(2)) {
      if (d.take(2) != "ok\n") std::abort();
      reply = std::max(reply, us(command, Clock::now()));
      waiting = 0;
    }
    bool audio = block < 750 && work * 3 >= block * 4000;
    if (due || d.openMask) worstTurn = std::max(worstTurn, us(time, Clock::now()));
    if (audio) {
      if (block % 30 == 0 || block % 30 == 25) {
        int v = block % 30 == 0 ? 100 : 0;
        for (int n = 0; n < 6; n++)
          d.synth.midi(1, v ? 144 : 128, 48 + n * 4, v);
        lateNote = std::max(lateNote, us(zero, Clock::now()) - block * (4000. / 3));
        if (!v) {
          if (d.synth.active()) std::abort();
          releases += 6;
        }
      }
      d.synth.render(out);
      for (float x : out)
        energy += x * x;
      ++block;
      miss += us(zero, Clock::now()) > block * (4000. / 3);
    }
    auto end = Clock::now();
    busy += us(time, end);
    if (!d.busy()) {
      auto delay = std::min(usb * 1000., block * (4000. / 3));
      std::this_thread::sleep_until(zero + nanoseconds(int64_t(delay * 1000)));
    }
  }
  if (releases != 150 || d.errors || d.synth.faults || energy <= 0 || waiting) std::abort();
  std::cout << MM_LUA << " " << clients << " " << active << " " << busy / 10000 << " " << worstTurn << " "
            << worstGap << " " << lateUsb << " " << lateNote << " " << reply << " " << miss << " "
            << energy << "\n";
}
int main() {
  std::cout << std::fixed << std::setprecision(3);
  std::cout << "linked clients busy work_pct maxTurn_us maxGap_us gapsOver1800 maxMidiLate_us "
               "peerReply_us lateBlocks energy\n";
  trial(0, false);
#if MM_LUA
  trial(1, false);
  trial(3, false);
  trial(1, true);
  trial(3, true);
#endif
}
