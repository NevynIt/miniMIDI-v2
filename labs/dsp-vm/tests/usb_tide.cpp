// Offline performance test with the same Fixed16 rack, MIDI packets and DSP
// code as the Pico.
#include "engine.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace engine {
bool receive(uint8_t *packet);
}
using namespace engine;
int main() {
  static_assert(channels == 2 && rate == 48000 && frames == 64);
  assert(init());
  reset();
  Frame in[frames]{}, out[frames]{};
  std::array<bool, 128> sounding{};
  std::vector<int> snapshot;
  std::vector<int> keys;
  int tick = -1, mode = -1, minor = -1, attacks = 0;
  auto block = [&](std::initializer_list<Midi> input = {}) {
    assert(process(in, out, input));
    keys.clear();
    uint8_t bytes[4];
    while (receive(bytes)) {
      auto [cin, status, k, val] = bytes;
      assert(cin == (status >> 4) && k < 128 && val < 128);
      if (status == 0xbf) {
        if (k == 117)
          snapshot.clear();
        if (k == 118)
          snapshot.push_back(val);
        if (k == 116)
          tick = val;
        if (k == 80)
          mode = val;
        if (k == 1)
          minor = val;
        continue;
      }
      assert(cin == 8 || cin == 9);
      assert(sounding[k] != (cin == 9));
      sounding[k] = cin == 9;
      attacks += cin == 9;
      keys.push_back(cin == 9 ? k : -k);
    }
  };
  auto check = [&](std::initializer_list<int> expected) {
    assert(keys == std::vector<int>(expected));
  };
  int peak = 0, stereo = 0;
  auto raw = std::fopen("build-tide/score.raw", "wb");
  assert(raw);
  for (unsigned bar = 0; bar < 8; ++bar) {
    long long power = 0;
    for (unsigned b = 0; b < 16 * 96; ++b) {
      block();
      if (!bar && !b)
        check({50, 54, 57});
      if (!bar && b == 96 * 2)
        check({61, 64}); // A3 shared by both keys.
      if (!bar && b == 96 * 3)
        check({-61, -64});
      if (!bar && b == 96 * 4)
        check({-54, 53});
      for (auto &f : out) {
        stereo += f.sample[0] != f.sample[1];
        for (auto v : f.sample) {
          power += int(v) * v;
          peak = std::max(peak, std::abs(int(v)));
        }
      }
      assert(std::fwrite(out, sizeof(Frame), frames, raw) == frames);
    }
    assert(power > 0 && std::none_of(sounding.begin(), sounding.end(),
                                     [](bool x) { return x; }));
  }
  std::fclose(raw);
  assert(stereo > rate * 8 && peak > 1000 && peak < 32767);
  std::printf(
      "Glass Tide loop, %d attacks, %d distinct stereo frames, peak %d\n",
      attacks, stereo, peak);
  block({{1, 11, 176, 119, 127}});
  check({50, 54, 57});
  assert(tick == 0 && mode == 127 && minor == 0);
  // A late connection must reconstruct the display without retriggering keys.
  tick = -1;
  block({{1, 11, 176, 119, 127}});
  check({});
  assert(tick == 0 && (snapshot == std::vector<int>{50, 54, 57}));
  block({{1, 9, 144, 60, 101}});
  check({-50, -54, -57, 62, 66, 69});
  assert(mode == 0);
  block({{1, 11, 176, 1, 127}});
  check({-66, 65});
  assert(minor == 127);
  block({{1, 9, 144, 60, 0}});
  check({-62, -65, -69});
  for (int i = 0; i < 2000; ++i) {
    block();
    check({});
  }
  block({{1, 11, 176, 74, 127},
         {1, 11, 176, 71, 90},
         {1, 11, 176, 72, 0},
         {1, 11, 176, 91, 0},
         {1, 11, 176, 7, 0},
         {1, 9, 144, 60, 101}});
  check({62, 65, 69});
  for (auto &f : out)
    assert(f.sample[0] == 0 && f.sample[1] == 0);
  block({{1, 11, 176, 7, 127}});
  assert(std::any_of(std::begin(out), std::end(out),
                     [](auto f) { return f.sample[0] != 0; }));
  for (auto &f : out)
    assert(f.sample[0] == f.sample[1]);
  block({{1, 11, 176, 123, 0}});
  check({-62, -65, -69});
  for (auto &f : out)
    assert(f.sample[0] == 0 && f.sample[1] == 0);
  block({{1, 11, 176, 80, 127}});
  check({50, 54, 57});
  assert(mode == 127 && tick == 0 && minor == 0);
  // Switching to live without a note releases the score and lets it decay.
  block({{1, 11, 176, 80, 0}});
  check({-50, -54, -57});
  assert(mode == 0);
  assert(std::any_of(std::begin(out), std::end(out),
                     [](auto f) { return f.sample[0] != 0; }));
  for (int i = 0; i < 100; ++i)
    block();
  // Stop clears the delay history as well as current voices. No ghost taps.
  block({{1, 11, 176, 123, 0}, {1, 11, 176, 91, 127}});
  for (int i = 0; i < 200; ++i) {
    block();
    for (auto &f : out)
      assert(!f.sample[0] && !f.sample[1]);
  }
  // Each panel control must affect rendered audio. A silent modulator
  // removes all dependence on its ratio.
  auto take = [&](uint8_t depth, uint8_t ratio, uint8_t release,
                  uint8_t space) {
    reset();
    block({{1, 11, 176, 74, depth},
           {1, 11, 176, 71, ratio},
           {1, 11, 176, 72, release},
           {1, 11, 176, 91, space},
           {1, 9, 144, 60, 100}});
    check({62, 66, 69});
    std::vector<int16_t> audio;
    for (int i = 0; i < 220; ++i) {
      if (i == 72)
        block({{1, 8, 128, 60, 0}});
      else
        block();
      for (auto &f : out)
        audio.push_back(f.sample[0]);
    }
    return audio;
  };
  auto dry = take(64, 32, 20, 0);
  assert(dry != take(64, 96, 20, 0));
  assert(dry != take(0, 32, 20, 0));
  assert(take(0, 32, 20, 0) == take(0, 96, 20, 0));
  assert(dry != take(64, 32, 20, 100));
  auto longer = take(64, 32, 115, 0);
  assert(dry != longer);
  assert(std::all_of(dry.end() - frames, dry.end(), [](auto n) { return !n; }));
  assert(std::any_of(longer.end() - frames, longer.end(),
                     [](auto n) { return n; }));
  std::puts("Late join, restart, shared pitches, live takeover, controls, "
            "release, mute and panic passed.");
}
