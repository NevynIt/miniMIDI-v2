#include "station.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <lua.hpp>

using namespace mm;
using Clock = std::chrono::steady_clock;
static auto micros(Clock::time_point a) {
  return std::chrono::duration<double, std::micro>(Clock::now() - a).count();
}
#define ENSURE(v)                                                                                        \
  do {                                                                                                   \
    if (!(v)) {                                                                                          \
      std::cerr << "invalid experiment at " << __LINE__ << "\n";                                         \
      std::exit(1);                                                                                      \
    }                                                                                                    \
  } while (0)
struct Samples {
  std::vector<double> times;
  void add(double elapsed) { times.push_back(elapsed); }
  double quantile(double percentile) {
    std::sort(times.begin(), times.end());
    return times[size_t((times.size() - 1) * percentile)];
  }
  void report(const char *label) {
    std::cout << label << ": p50 " << quantile(.5) << ", p99 " << quantile(.99) << ", max " << quantile(1)
              << " us\n";
  }
};
static void finish(Station &s) {
  while (s.busy())
    s.step(s.now + 1);
  ENSURE(!s.errors);
}
static void isolation() {
  Library f;
  Station a(f), b(f);
  for (int p = 0; p < 3; p++) {
    a.line(p, "lua");
    a.line(p, "x=123");
    finish(a);
    std::cout << p + 1 << " independent states after x=123: " << a.synth.memory.lua << " B\n";
  }
  a.line(0, "mm.synth.note=nil");
  finish(a);
  a.line(1, "assert(type(mm.synth.note)=='function')");
  finish(a);
  b.line(0, "lua");
  // Alternative prototype: a coroutine per client and a private _ENV falling
  // through to the same module table and standard libraries.
  lua_State *root = b.jobs[0]->state;
  lua_State *peers[3]{};
  for (auto &peer : peers) {
    peer = lua_newthread(root);
    lua_newtable(peer);
    lua_newtable(peer);
    lua_pushglobaltable(peer);
    lua_setfield(peer, 2, "__index");
    lua_setmetatable(peer, 1);
    ENSURE(luaL_loadstring(peer, "x=123") == LUA_OK);
    lua_pushvalue(peer, 1);
    lua_setupvalue(peer, 2, 1);
    ENSURE(lua_pcall(peer, 0, 0, 0) == LUA_OK);
  }
  std::cout << "3 shared-state environments: " << b.synth.memory.lua << " B\n";
  auto run = [](lua_State *L, const char *s) {
    ENSURE(luaL_loadstring(L, s) == LUA_OK);
    lua_pushvalue(L, 1);
    lua_setupvalue(L, 2, 1);
    ENSURE(lua_pcall(L, 0, 0, 0) == LUA_OK);
  };
  run(peers[0], "x=3; mm.synth.note=nil");
  run(peers[1], "assert(x==123 and mm.synth.note==nil)");
  std::cout << "Peer binding edit: visible in shared prototype, isolated in separate states\n";
}
static void memory() {
  Library f;
  Station s(f);
  auto &m = s.synth.memory;
  m.capacity = 96 * 1024;
  Samples create, compile, close, install, run;
  for (int i = 0; i < 1500; i++) {
    auto start = Clock::now();
    s.line(0, "lua");
    create.add(micros(start));
    s.take(0);
    start = Clock::now();
    s.line(0, "local t={} for n=1,600 do t[n]=n end");
    compile.add(micros(start));
    start = Clock::now();
    finish(s);
    run.add(micros(start));
    start = Clock::now();
    s.line(0, "exit");
    close.add(micros(start));
    s.take(0);
    ENSURE(!m.lua);
  }
  create.report("open");
  compile.report("compile 600-item loop");
  run.report("execute loop");
  close.report("close");
  for (int i = 0; i < 120; i++) {
    auto start = Clock::now();
    s.line(0, "run /flash/orbit.lua");
    finish(s);
    s.take(0);
    install.add(micros(start));
  }
  install.report("Orbit including creation and teardown");
  std::cout << "Orbit heap peak " << s.lastPeak << " B, remaining " << m.lua << " B\n";
  for (int n : {0, 1, 3, 0}) {
    for (int p = 0; p < n; p++)
      s.line(p, "lua");
    auto available = m.free() / 2;
    ENSURE(s.synth.reserveDelay(available));
    std::cout << n << " open shells: Lua " << m.lua << " B, contexts " << m.contexts
              << " B, admitted delay " << m.audio << " B\n";
    for (int p = 0; p < n; p++)
      s.stop(p);
    ENSURE(s.synth.reserveDelay(0));
  }
  // With the full delay the next interpreter is denied. A single impulse
  // must return from the last element, exercising the recovered RAM.
  s.synth.panic();
  ENSURE(s.synth.reserveDelay(m.capacity / 2));
  s.synth.live.gain = .5;
  s.synth.live.feedback = .5;
  s.synth.live.wave[0] = 30000;
  s.synth.note(69, 127);
  float out[frames];
  s.synth.render(out);
  s.synth.note(69, 0);
  float expect = out[0] * .5f;
  s.line(0, "lua");
  ENSURE(s.errors == 1 && !s.jobs[0]);
  for (size_t i = 0; i < m.capacity / 2 / frames; i++)
    s.synth.render(out);
  ENSURE(std::abs(out[0] - expect) < .0001);
  std::cout << "Full-delay echo " << out[0] << " at sample " << m.capacity / 2 << ", new shell refused\n";
}
static void diagnostics() {
  Library files;
  Station s(files);
  auto &m = s.synth.memory;
  Samples startup, probe, status, quiet, awake;
  size_t staging = 0, bootPeak = 0, probePeak = 0;
  for (int i = 0; i < 120; ++i) {
    auto t = Clock::now();
    s.line(0, "boot /flash/orbit.lua");
    staging = m.contexts;
    finish(s);
    s.take(0);
    startup.add(micros(t));
    bootPeak = s.lastPeak;
    ENSURE(!m.lua && !m.contexts && s.synth.live.count == 8);
    t = Clock::now();
    s.line(0, "status");
    ENSURE(!s.take(0).empty());
    status.add(micros(t));
    ENSURE(!s.openMask);
    t = Clock::now();
    s.line(0, "run /flash/probe.lua");
    finish(s);
    ENSURE(!s.take(0).empty());
    probe.add(micros(t));
    probePeak = s.lastPeak;
    ENSURE(!m.lua && !m.contexts);
  }
  startup.report("boot with Orbit");
  status.report("native status");
  probe.report("diagnostic including lifecycle");
  std::cout << "boot Lua peak " << bootPeak << " B, context with staging " << staging
            << " B, disposable diagnostic Lua peak " << probePeak << " B\n";
  s.line(0, "start /flash/sweep.lua");
  ENSURE(s.step(s.now));
  for (int i = 0; i < 1000; ++i) {
    auto t = Clock::now();
    ENSURE(!s.step(s.now + 1));
    quiet.add(micros(t));
    t = Clock::now();
    ENSURE(s.step(s.now + 24));
    // A hook can preempt this iteration before mm.sleep. Include the extra
    // turns needed to finish the update at the same simulated time.
    while (s.step(s.now)) {
    }
    ENSURE(s.running(3) && s.jobs[3]->wake == s.now + 25);
    awake.add(micros(t));
  }
  ENSURE(!s.errors && s.running(3));
  std::cout << "Background sweep Lua " << m.lua << " B, peak " << s.jobs[3]->peak << " B\n";
  quiet.report("sleeping sweep poll");
  awake.report("sweep update");
  s.stop(3);
  ENSURE(!s.openMask && m.free() == m.capacity);
}
static void schedules() {
  for (auto slice : {128u, 512u, 2048u, 50000u}) {
    Library f;
    Station s(f);
    s.limits.slice = slice;
    Samples turns, elapsed;
    unsigned reads = 0;
    for (int i = 0; i < 80; i++) {
      for (int p = 0; p < 3; p++)
        s.exec(p, "local x=0 for i=1,30000 do x=(x+i)%117 end;assert(x<117)");
      auto t = Clock::now(), last = t;
      while (s.busy()) {
        s.step(0);
        auto end = Clock::now();
        auto us = std::chrono::duration<double, std::micro>(end - last).count();
        turns.add(us);

        last = Clock::now();
        reads++;
      }
      elapsed.add(micros(t));
      ENSURE(!s.errors && !s.synth.memory.lua);
    }
    std::cout << "slice " << slice << " · " << reads << " turns, median 3-job total "
              << elapsed.quantile(.5) << " us · ";
    turns.report("uninterrupted turn");
  }
}
static void renderTest(int clients, bool working) {
  Library f;
  Station s(f);
  s.line(0, "run /flash/orbit.lua");
  finish(s);
  s.synth.panic();
  s.synth.live.select("lowpass");
  s.synth.prepare();
  for (int p = 0; p < clients; p++)
    s.line(p, "lua");
  Samples turns, renders, encounters;
  double total = 0, maxTurn = 0;
  int over = 0, releases = 0;
  for (int block = 0; block < 3000; block++) {
    auto t = Clock::now();
    if (working && block % 20 == 0) {
      for (int p = 0; p < clients; p++) {
        s.line(p, p == 0   ? "for i=1,45 do print(i) end"
                  : p == 1 ? "local t={} for i=1,300 do t[i]={i} end"
                           : "mm.lua.compile('B'):pack({60})");
      }
    }
    if (s.openMask) s.step(block * 4 / 3);
    auto cost = micros(t);
    maxTurn = std::max(cost, maxTurn);
    turns.add(cost);
    if (block % 30 == 0 || block % 30 == 25) {
      int v = block % 30 == 0 ? 100 : 0;
      for (int k = 0; k < 6; k++)
        s.synth.midi(1, v ? 144 : 128, 60 + k * 3, v);
      if (!v) {
        ENSURE(!s.synth.active());
        releases += 6;
      }
      encounters.add(micros(t));
    }
    float audio[frames];
    auto r = Clock::now();
    s.synth.render(audio);
    renders.add(micros(r));
    for (auto x : audio)
      total += x * x;
    over += micros(t) > 1e6 * frames / rate;
  }
  ENSURE(s.errors == 0 && s.synth.faults == 0 && total > 0 && releases == 600);
  std::cout << "clients " << clients << (working ? " busy" : " quiet") << ": max dispatch+slice "
            << maxTurn << ", max event service " << encounters.quantile(1) << ", max render "
            << renders.quantile(1) << " us, >1333 us " << over << ", lost releases " << 600 - releases
            << ", output energy " << total << ", dropped print bytes " << s.ports[0].dropped << "\n";
}
int main() {
  std::cout << std::fixed << std::setprecision(3);
  isolation();
  memory();
  diagnostics();
  schedules();
  renderTest(0, false);
  renderTest(1, false);
  renderTest(3, false);
  renderTest(1, true);
  renderTest(3, true);
}
