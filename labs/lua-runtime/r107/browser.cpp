#include "rig.hpp"
#include <emscripten/emscripten.h>

#define API extern "C" EMSCRIPTEN_KEEPALIVE
namespace {
test::Rig r;
int16_t audio[96 * 25];
} // namespace

API int loadSet(int second, int bank) {
  // A fresh factory transport on each audition. Use the actual Home pads.
  r.~Rig();
  new (&r) test::Rig(bank != 0);
  r.choose(second);
  return int(r.player.sets.active);
}
API void playSet(unsigned mode) {
  if (mode <= test::Free && !r.m.seq.transport().playing) r.play(test::Mode(mode));
}
API void stopSet() {
  r.mode = test::Free;
  r.tap(81);
  r.render();
}
API void gesture(int id, int value) {
  if (r.mode != test::Free || !r.m.seq.transport().playing) return;
  if (id >= 0 && id < 4) r.tap(82 + id);
  if (id == 4 || id == 5) r.tap(64 + id - 4);
  if (id == 6) r.send(0, value ? 144 : 128, 62, value ? 88 : 0);
  if (id == 7) r.send(0, 176, 64, value ? 127 : 0);
}
API unsigned meter(int i) {
  switch (i) {
  case 0:
    return r.frame;
  case 1:
    return r.attacks;
  case 2:
    return r.gap;
  case 3:
    return r.hash;
  case 4:
    return r.m.drops;
  case 5:
    return r.m.seq.transport().playing;
  case 6:
    return r.m.song.tempo;
  case 7:
    return r.m.attacks.hits[1];
  case 8:
    return r.m.seq.transport().position / mini::step;
  case 9:
    for (auto &v : r.m.voice)
      if (v.tr == 2 && v.src == 0 && v.key == 62 && v.held) return v.down ? 1 : 2;
    return 0;
  case 10:
    return r.m.pedal[0];
  case 11:
    return r.p.row;
  case 12:
    return r.peak;
  case 13:
    return r.m.attacks.steals;
  default:
    return 0;
  }
}
API int head(int t, int prop) {
  if (unsigned(t) >= 8) return -1;
  auto h = r.m.seq.head(t);
  if (prop == 0) return h.enabled ? h.slot : -1;
  if (prop == 1) return h.pending;
  return h.position / mini::step;
}
API int cell(int t, int scene, int step, int lane) {
  if (unsigned(t) >= live::N || unsigned(scene) >= live::Rows || unsigned(step) >= live::Length ||
      unsigned(lane) >= unsigned(t ? 1 : live::maxHits))
    return 0;
  auto x = r.m.song.part(t, scene, lane).steps[step];
  return x.key | (x.vel << 8);
}
API int16_t *chunk(int blocks) {
  if (blocks < 1 || blocks > 25) return nullptr;
  for (int i = 0; i < blocks; ++i) {
    r.render();
    memcpy(audio + i * 96, r.pcm, sizeof r.pcm);
  }
  return audio;
}
