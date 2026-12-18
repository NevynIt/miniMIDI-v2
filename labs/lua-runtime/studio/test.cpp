#include "station.hpp"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
namespace studio {
int step, bpm = 98;
bool playing;
std::vector<std::string> ops;
bool control(const char *line) {
  ops.emplace_back(line);
  if (ops.back() == "start") playing = true;
  return ops.back() != "scene 99";
}
int read(const char *k, unsigned i) {
  if (!strcmp(k, "seq")) return i == 1 ? playing : i == 2 ? bpm : i == 3 ? step : -1;
  if (!strcmp(k, "routes") && i == 10) return 18;
  return -1;
}
} // namespace studio
int active[3][128], ons, offs, cc, program;
void emit(int p, int s, int a, int b) {
  assert(p >= 1 && p <= 2 && a >= 0 && a < 128 && b >= 0 && b < 128);
  if (s == 144) {
    assert(!active[p][a]);
    ++active[p][a];
    ++ons;
  }
  if (s == 128) {
    assert(active[p][a]);
    --active[p][a];
    ++offs;
  }
  cc += s == 176;
  program += s == 192;
}
int main() {
  using namespace studio;
  mm::Library files(2048);
  mm::Station station(files);
  auto &budget = station.synth.memory;
  budget.capacity = 40 * 1024;
  station.synth.notify = emit;
  station.limits.slice = 96;
  station.limits.perState = 36 * 1024;
  std::ifstream input("studio/show.lua");
  std::string src{std::istreambuf_iterator<char>(input), {}};
  assert(!src.empty() && src.size() <= 1536);
  auto finish = [&] {
    std::cout << station.take(0);
    assert(!station.errors && !station.openMask && budget.free() == budget.capacity);
  };
  station.exec(0, R"(
 local S=mm.studio
 assert(S.get("routes",10)==18 and S.get("absent")==nil)
 assert(S.send("bus",0,1,55) and S.send("score flip 1 0 2"))
 assert(not S.send("scene",99))
 for _,s in ipairs{"","show 0","quiet","bank 0","slot 1","install","unscript","eval","@start","key\nquiet","cc\0halt","startx",string.rep('x',768)} do assert(not pcall(S.send,s)) end
 assert(not pcall(S.send,"master",-1))
 assert(not pcall(S.get,"seq",-1))
 )");
  while (station.busy())
    station.step(0);
  finish();
  assert(ops.size() == 3 && ops[0] == "bus 0 1 55");
  for (int trial = 0; trial < 4; trial++) {
    step = trial == 3 ? 5 : 0;
    bpm = 98;
    playing = trial != 0;
    ops.clear();
    ons = offs = cc = program = 0;
    assert(station.exec(0, src, mm::Mode::Background, "Tide"));
    for (int k = step; k <= 144 && station.busy(); k++) {
      if (k == 48) bpm = 185;
      step = trial == 2 && k == 24 ? 0 : k;
      if (trial == 1 && k == 24) playing = false;
      for (int t = 0; t < 15000 / bpm; t++)
        station.step(station.now + 1);
      if (trial == 3 && k < 16) assert(!ons && ops.empty());
    }
    finish();
    assert(ons == offs);
    if (!trial) {
      assert(ons == 80 && cc == 64 && program == 16);
      assert((ops == std::vector<std::string>{"start", "scene 0", "scene 1", "scene 1", "scene 2",
                                              "scene 2", "scene 1", "scene 0", "scene 0"}));
    } else if (trial == 3) {
      assert(ons == 80 && ops.size() == 8);
    } else
      assert(ons > 0 && ons < 80);
    std::cout << "peak " << station.lastPeak << " balanced notes " << offs << " remaining " << budget.lua
              << "\n";
  }
}
