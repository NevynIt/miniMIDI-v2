#include "replay.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <thread>
#include <unistd.h>

namespace {
using namespace std::chrono;
using Clock = steady_clock;
using Time = Clock::time_point;
long ns(Time a, Time b) {
  return duration_cast<nanoseconds>(b - a).count();
}
struct Row {
  long start = 0, work = 0, render = 0, turn = -1, gc = 0;
  unsigned steps = 0, full = 0, requests = 0, callbacks = 0;
  uint32_t hash = 0;
  size_t heap = 0;
};
#if MM_LUA
Row *current = nullptr;
struct Collection {
  Time start = Clock::now();
  ~Collection() {
    if (current) current->gc = std::max(current->gc, ns(start, Clock::now()));
  }
};
#endif
} // namespace
#if MM_LUA
// Observe actual automatic Lua 5.4 pauses. Use link-time wrapping only for
// the host comparator, and exclude loading, teardown and reporting.
extern "C" void __real_luaC_step(lua_State *);
extern "C" void __real_luaC_fullgc(lua_State *, int);
extern "C" void __wrap_luaC_step(lua_State *p) {
  Collection scope;
  if (current) ++current->steps;
  __real_luaC_step(p);
}
extern "C" void __wrap_luaC_fullgc(lua_State *p, int n) {
  Collection scope;
  if (current) ++current->full;
  __real_luaC_fullgc(p, n);
}
#endif
namespace atlas {
int measure(int argc, char **argv) {
  constexpr char path[] = "build-r86/atlas.mml";
  constexpr char stop[] = "/tmp/minimidi-watch-20261219/STOP";
  mm::Library files;
  mm::Station station(files);
  auto &synth = station.synth;
  auto &mem = synth.memory;
  if (mm::View(argv[1]) == "prepare") {
    assert(boot(station));
    auto image = synth.live.encode();
    std::ofstream out(path, std::ios::binary);
    out.write(image.data(), image.size());
    assert(out.good());
    printf("Atlas image %zu B, setup Lua peak %zu B, closed %zu B\n", image.size(), mem.peak, mem.lua);
    return 0;
  }
  assert(argc == 4);
  int mode = atoi(argv[1]);
  assert(mode >= 0 && mode <= 4 && (MM_LUA || !mode));
  std::ifstream src(path, std::ios::binary);
  std::string image((std::istreambuf_iterator<char>(src)), {});
  assert(station.restore(image));
  assert(synth.live.encode() == image);
  Surface d(station);
  auto start = Clock::now();
  assert(d.configure(Policy(mode)));
  auto setup = ns(start, Clock::now());
  auto setupPeak = mem.peak;
  auto initial = mem.peak = mem.lua;
  auto contexts = mem.contexts;
  auto rows = std::make_unique<Row[]>(blocks);
  auto pcm = std::make_unique<int16_t[]>(blocks * mm::frames);
  Capture c;
  auto zero = Clock::now() + milliseconds(10);
  for (unsigned block = 0; block < blocks; block++) {
    if (block % 75 == 0 && access(stop, F_OK) == 0) return 2;
    auto &r = rows[block];
    auto due = zero + nanoseconds(int64_t(block) * 1000000000 / 750);
    std::this_thread::sleep_until(due);
    auto a = Clock::now();
#if MM_LUA
    current = &r;
#endif
    auto calls = d.calls();
    performance(block, [&](Midi m) {
      ++r.requests;
      if (m.cable == 1 && m.status == 176 && m.data == 49) {
        auto then = Clock::now();
        deliver(d, m, block);
        r.turn = ns(then, Clock::now());
        if (d.feedback().choosing) r.turn = -1;
      } else
        deliver(d, m, block);
    });
    d.refresh();
    auto b = Clock::now();
    c.render(station);
    std::copy_n(c.pcm, mm::frames, pcm.get() + block * mm::frames);
    auto end = Clock::now();
#if MM_LUA
    current = nullptr;
#endif
    r.start = ns(zero, a);
    r.work = ns(a, end);
    r.render = ns(b, end);
    r.hash = c.hash;
    r.heap = mem.lua;
    r.callbacks = d.calls() - calls;
  }
  assert(c.nonzero == blocks && !synth.faults && d.releases == 72 && d.starts == 72 && d.switches == 12);
  assert(!d.pages[0].failures && !d.pages[1].failures && d.calls() == (mode >= 3 ? 1044u : 0u));
  auto peak = mem.peak, final = mem.lua;
  start = Clock::now();
  assert(d.configure(Policy::Native));
  auto close = ns(start, Clock::now());
  assert(mem.lua + mem.stack + mem.contexts == 0 && !station.openMask);
  std::string name = std::string("build-r86/timing/") + argv[2] + "-" + argv[3];
  std::ofstream out(name + ".csv");
  out << "block,start_ns,work_ns,render_ns,k2_ns,gc_max_ns,steps,full,midi,calls,heap,hash\n";
  for (unsigned i = 0; i < blocks; i++) {
    auto &r = rows[i];
    out << i << ',' << r.start << ',' << r.work << ',' << r.render << ',' << r.turn << ',' << r.gc << ','
        << r.steps << ',' << r.full << ',' << r.requests << ',' << r.callbacks << ',' << r.heap << ','
        << r.hash << '\n';
  }
  std::ofstream binary(name + ".pcm", std::ios::binary);
  binary.write(reinterpret_cast<char *>(pcm.get()), sizeof(int16_t) * mm::frames * blocks);
  assert(out.good() && binary.good());
  printf("%s,%s,%ld,%ld,%zu,%zu,%zu,%zu,%zu,%08x,%u,%zu,%zu\n", argv[2], argv[3], setup, close, setupPeak,
         initial, contexts, peak, final, c.hash, d.edits, sizeof(Surface), sizeof(mm::Station));
  return 0;
}
} // namespace atlas
