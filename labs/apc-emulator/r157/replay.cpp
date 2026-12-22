#include "band.hpp"
#include <cassert>
#include <cstdio>

static Band band;
static uint32_t hash = 1;
static int render(int blocks) {
  int peak = 0;
  int16_t pcm[96];
  for (int i = 0; i < blocks; ++i) {
    band.render(pcm, 48);
    for (auto x : pcm) {
      hash = hash * 33 + uint16_t(x);
      peak = std::max(peak, std::abs(int(x)));
    }
  }
  return peak;
}
static int held(int port) {
  int count = 0;
  for (auto &v : band.music.voice)
    if (v.held && v.src == port)
      ++count;
  return count;
}
static void tap(apc::Surface &s, int n) {
  assert(s.input(band.frame, 1, 144, n, 127));
  assert(s.input(band.frame, 1, 128, n, 0));
}
int main() {
  auto &a = band.a, &b = band.b;
  auto &f = band.frame;
  auto &p = band.project;
  assert(!render(4));
  assert(a.input(f, 0, 144, 62, 99));
  int keys = render(100);
  assert(keys > 0 && held(0) == 1);
  tap(a, 98);
  tap(a, 27); // 32 steps, Reed
  assert(a.panel.page == live::Detail && b.panel.page == live::MIDI);
  tap(b, 34);
  tap(b, 33); // repatch keys to Bass
  assert(held(0) == 1);
  assert(b.input(f, 0, 144, 62, 91));
  render(30);
  assert(held(1) == 1);
  assert(a.input(f, 0, 176, 64, 127) && a.input(f, 0, 128, 62, 0));
  assert(held(0) == 1 && held(1) == 1);
  assert(a.disconnect(f));
  int remaining = render(350);
  assert(remaining > 0 && held(1) == 1 && !held(0));
  assert(a.connect(f));
  assert(b.input(f, 0, 128, 62, 0));
  render(2500);
  assert(!render(10));
  tap(b, 98);
  tap(b, 35);
  tap(b, 82); // launch first scene
  assert(p.playing);
  int music = render(180);
  assert(music > 0 && a.input(f, 0, 144, 67, 110));
  tap(b, 83);
  assert(p.cursor[2].pending == 1);
  assert(a.disconnect(f));
  assert(render(2200) > 0 && p.song.slot[2] == 1 && p.playing && !held(0));
  assert(a.connect(f));
  tap(a, 98);
  tap(a, 37);
  tap(a, 16);
  assert(render(90) > 0);
  assert(a.input(f, 1, 144, 98, 127));
  tap(a, 81);
  assert(p.panic && !render(100) && !band.music.drops &&
         !band.music.seq.stats().overflow);
  printf("48k stereo PCM16 frames %llu, peaks keys %d peer %d scene %d, "
         "silence 0, drops 0, hash %08x\n",
         static_cast<unsigned long long>(f), keys, remaining, music, hash);
}
