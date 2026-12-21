#include "author.hpp"
#include "fixture.hpp"
#include "vectors.hpp"
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
using namespace demo;
using Clock = std::chrono::steady_clock;
static Band band;
constexpr int trials = 1000;
struct Timing {
  double us[trials]{};
  template <class Job> void sample(int i, Job job) {
    auto start = Clock::now();
    job();
    auto end = Clock::now();
    us[i] = std::chrono::duration<double, std::micro>(end - start).count();
  }
  void print(const char *label) {
    std::sort(us, us + trials);
    std::printf("%-27s %8.3f %8.3f %9.3f\n", label, us[499], us[989], us[999]);
  }
};
int main() {
  std::ifstream input("r118/reed.lua");
  std::string source{std::istreambuf_iterator<char>(input), {}};
  assert(!source.empty());
  author::Phrase phrase;
  auto &music = band.music;
  auto &c = band.console;
  Timing lua, prepared, parse, publish, dense, render;
  u32 id = 0;
  size_t peak = 0;
  for (int i = 0; i < trials; i++) {
    lua.sample(i, [&] { assert(phrase.compile(source.c_str())); });
    peak = std::max(peak, phrase.peak);
    assert(!phrase.live && phrase.count == 4);
    Upload single(++id, c.revision(), band.block + 1);
    assert(!std::memcmp(phrase.bytes, single.bytes, 64));
    // Alternate C5/A4 on successive takes so no run is a no-op.
    if (i & 1) {
      single.parts[3].data[9] = single.bytes[48] = 72;
      pair(single.first.data + 18, crc(single.bytes, 64));
    }
    parse.sample(i, [&] {
      const char *rx = band.input("M1H0100A14B\n");
      assert(!std::strncmp(rx, "M1H010000", 9));
    });
    prepared.sample(i, [&] { assert(single.stage(c) == Code::ready); });
    render.sample(i, [&] { music.render(band.pcm, 48); });
    ++band.block;
    publish.sample(i, [&] { c.begin(band.block); });
    assert(c.receipt().code == Code::applied && music.song.clip[2][0].steps[24].key == single.bytes[48]);
  }
  for (int i = 0; i < trials; i++) {
    Upload many(++id, c.revision(), band.block + 1, 701, 32);
    if (i & 1)
      for (int j = 0; j < 4; j++)
        for (int k = 0; k < 8; k++)
          many.bytes[j * 16 + k * 2] = many.parts[j].data[9 + k * 2] = 74;
    pair(many.first.data + 18, crc(many.bytes, 64));
    assert(many.stage(c) == Code::ready);
    music.render(band.pcm, 48);
    ++band.block;
    dense.sample(i, [&] { c.begin(band.block); });
    assert(c.receipt().code == Code::applied);
  }
  assert(!music.drops && c.revision() == 2001);
  std::printf("Host microseconds · %d unpaced trials each\n", trials);
  std::puts("Operation                     median      p99       max");
  lua.print("Load, run and close Lua");
  parse.print("Discover via line");
  prepared.print("Prepare six commands");
  publish.print("One pitch at boundary");
  dense.print("Dense 32-cell boundary");
  render.print("48-frame render only");
  std::printf("Lua allocator peak %zu B, retained %zu B. Precompiled bytes 64.\n", peak, phrase.live);
  std::printf("Applied %u. Rendered %u frames. Drops %u.\n", id, music.frames, music.drops);
}
