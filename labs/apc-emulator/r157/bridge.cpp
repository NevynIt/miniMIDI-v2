#include "band.hpp"
#include <emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
static Band band;
static apc::Surface &unit(int i) { return i ? band.b : band.a; }
static int16_t pcm[4096];
API int midi(int i, int cable, int status, int n, int v) {
  return unit(i).input(band.frame, cable, status, n, v);
}
API int attach(int i, int on) {
  return on ? unit(i).connect(band.frame) : unit(i).disconnect(band.frame);
}
API int page(int i) { return unit(i).panel.page; }
API int beat(int i) { return unit(i).panel.visibleBeat(); }
API const char *part(int i) {
  auto &p = unit(i).panel;
  return live::names[p.page == live::Play ? 0 : p.t];
}
API const char *message(int i) { return unit(i).panel.msg; }
API int state() {
  auto &p = band.project;
  return p.panic ? 3 : p.recording ? 2 : p.playing ? 1 : 0;
}
API int level() { return band.project.song.master; }
API const uint8_t *lights(int i) {
  static apc::Feedback f;
  static_assert(sizeof f == 293);
  if (!unit(i).feedback(band.frame, f))
    return nullptr;
  return reinterpret_cast<const uint8_t *>(&f);
}
API int16_t *render(int blocks) {
  band.render(pcm, 64 * std::clamp(blocks, 1, 32));
  return pcm;
}
