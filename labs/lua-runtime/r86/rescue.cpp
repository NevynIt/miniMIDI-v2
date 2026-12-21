// Unpaced fault drill, separate from the identical-load, paced comparisons.
#include "replay.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <unistd.h>
using namespace atlas;
namespace {
using Clock = std::chrono::steady_clock;
long elapsed(Clock::time_point a, Clock::time_point b) {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count();
}
} // namespace
int main() {
  mm::Library files;
  mm::Station station(files);
  assert(boot(station));
  Surface d(station);
  assert(d.configure(Policy::Live));
  Capture sink;
  auto &synth = station.synth;
  auto *peer = d.pages[voice].job.get();
  auto send = [&](Midi m) { deliver(d, m, synth.blocks); };
  puts("trial,exit,switch_ns,load_ns,timeout_close_ns,fault_block_ns,exit_ns,restore_ns");
  for (int i = 0; i < 256; ++i) {
    if (access("/tmp/minimidi-watch-20261219/STOP", F_OK) == 0) return 2;
    bool panic = i % 2;
    d.resume();
    choose(voice, send);
    for (int key : {71, 74, 78, 81, 83, 86})
      send({0, 144, key, 95});
    send({0, 176, 74, 63});
    sink.render(station);
    auto a = Clock::now();
    choose(space, send);
    auto b = Clock::now();
    assert(d.install(space, Policy::Live, mm::asset("runaway.lua")));
    auto c = Clock::now();
    if (panic) {
      send({0, 176, 64, 127});
      for (int k : {71, 74, 78, 81, 83, 86})
        send({0, 128, k, 0});
    }
    auto old = d.feedback();
    auto start = Clock::now();
    send({1, 176, 49, 1});
    auto stopped = Clock::now();
    d.refresh();
    sink.render(station);
    auto rendered = Clock::now();
    auto f = d.feedback();
    assert(f.revision == old.revision && f.value[2] == 63 && f.keys == 6 && sink.peak > 0);
    assert(peer == d.pages[voice].job.get() && !d.pages[space].job &&
           d.pages[space].fault == Fault::Limit);
    auto e = Clock::now();
    if (panic)
      d.panic();
    else {
      send({1, 176, 49, 1});
      for (int k : {71, 74, 78, 81, 83, 86})
        send({0, 128, k, 0});
    }
    auto exit = Clock::now();
    assert(!d.feedback().keys && !d.feedback().sustained && d.feedback().value[2] == (panic ? 63 : 64));
    sink.render(station);
    assert(panic ? !synth.active() && !sink.peak : sink.peak > 0);
    d.resume();
    auto recover = Clock::now();
    assert(d.install(space, Policy::Live));
    auto reloaded = Clock::now();
    send({1, 176, 49, 127});
    assert(d.feedback().value[2] == (panic ? 62 : 63));
    printf("%d,%s,%ld,%ld,%ld,%ld,%ld,%ld\n", i, panic ? "panic" : "release", elapsed(a, b),
           elapsed(b, c), elapsed(start, stopped), elapsed(start, rendered), elapsed(e, exit),
           elapsed(recover, reloaded));
  }
  assert(!synth.faults && d.releases == 1536 && d.starts == d.releases && d.pages[space].failures == 256);
  assert(d.configure(Policy::Native) && !station.openMask && !synth.memory.lua && !synth.memory.contexts);
}
