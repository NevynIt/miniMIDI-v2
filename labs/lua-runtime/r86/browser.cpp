// Memory-only sink. WebAssembly never opens MIDI, Web Audio or serial devices.
#include "walk.hpp"
#include <cstdio>
#include <emscripten/emscripten.h>
#include <optional>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
namespace {
using namespace atlas;
struct Session {
  mm::Library files;
  mm::Station station{files};
  std::optional<Surface> desk;
  Capture sink;
  int16_t samples[256]{}, recent[150 * 64]{};
  unsigned block = 0, step = 0;
};
std::unique_ptr<Session> run;
} // namespace
API int fresh(int policy) {
  if (unsigned(policy) > 4) return 0;
  run = std::make_unique<Session>();
  auto &s = run->station;
  if (!boot(s)) return 0;
  run->desk.emplace(s);
  s.synth.memory.peak = 0;
  return run->desk->configure(Policy(policy));
}
API void advance(int count, int workload) {
  auto &r = *run;
  for (int n = 0; n < count && n < 150; n++) {
    if (workload && r.block < blocks) performance(r.block, [&](Midi m) { deliver(*r.desk, m, r.block); });
    r.desk->refresh();
    r.sink.render(r.station);
    if (!r.desk->feedback().stopped)
      ++r.step;
    else
      r.step = 0;
    for (int i = 0; i < 64; i++) {
      r.recent[n * 64 + i] = r.sink.pcm[i];
      r.samples[(r.block % 4) * 64 + i] = r.sink.pcm[i];
    }
    ++r.block;
  }
}
API const int16_t *recent() {
  return run->recent;
}
API const int16_t *wave() {
  return run->samples;
}
API int guide(unsigned n) {
  return walk(*run->desk, n, run->block);
}
API void eventMidi(unsigned port, int status, int data, int value) {
  deliver(*run->desk, {port, status, data, value}, run->block);
}
API void selectPage(int page) {
  if (unsigned(page) > 1) return;
  choose(page, [&](Midi m) { deliver(*run->desk, m, run->block); });
}
API const char *source(unsigned page) {
  return mm::asset(page < 2 ? sources[page] : "runaway.lua").data();
}
API int installPage(unsigned page, int live, const char *script) {
  return run->desk->install(page, live ? Policy::Live : Policy::Dormant, script);
}
API void closePage(unsigned index) {
  if (index >= 2) return;
  auto &page = run->desk->pages[index];
  page.enabled = false;
  page.job.reset();
}
API const char *readout() {
  static char state[768];
  auto &r = *run;
  auto &d = *r.desk;
  auto f = d.feedback();
  auto &p = d.pages[f.page];
  auto &m = r.station.synth.memory;
  auto &pads = p.map.pads;
  snprintf(
      state, sizeof state,
      R"({"page":%u,"revision":%u,"values":[%d,%d,%d],"main":%d,"motion":%d,"lamp":%d,"pads":[%d,%d,%d,%d,%d,%d,%d,%d],"keys":%u,"pedal":%d,"panic":%d,"block":%u,"step":%u,"nonzero":%u,"hash":"%08x","voices":%u,"calls":%u,"fault":%u,"faults":%u,"enabled":[%d,%d],"resident":%d,"heap":%zu,"contexts":%zu,"peak":%zu,"switches":%u,"choosing":%d})",
      f.page, f.revision, f.value[0], f.value[1], f.value[2], int(p.map.main), int(p.map.motion), f.lamp,
      pads[0], pads[1], pads[2], pads[3], pads[4], pads[5], pads[6], pads[7], f.keys, f.sustained,
      f.stopped, r.block, r.step ? ((r.step - 1) * 64 / 7200) % 32 : 0, r.sink.nonzero, r.sink.hash,
      r.station.synth.active(), d.calls(), unsigned(p.fault), d.pages[0].failures + d.pages[1].failures,
      d.pages[0].enabled, d.pages[1].enabled, !!p.job, m.lua, m.contexts, m.peak, d.switches, f.choosing);
  return state;
}
