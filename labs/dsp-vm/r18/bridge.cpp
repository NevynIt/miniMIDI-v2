#include "host.hpp"
#include <emscripten.h>
#include <bit>
#include <algorithm>

namespace footprint {
extern size_t used, peak, calls, releases;
}
using namespace r18;
namespace {
std::unique_ptr<Host> session;
band::Transfer packets[2];
unsigned cursor = Start;
Output output;
List extra;
std::string message;
unsigned activeBytes = 0, stagedBytes = 0, peakBytes = 0, heapOps = 0, baseline = 0;
} // namespace
#define API extern "C" EMSCRIPTEN_KEEPALIVE
API const char *source(unsigned n) { return n < std::size(presets) ? presets[n] : ""; }
API void restart() {
  session.reset();
  std::string{}.swap(message);
  baseline = footprint::used;
  session = std::make_unique<Host>();
  activeBytes = footprint::used - baseline;
  stagedBytes = peakBytes = heapOps = 0;
  packets[0] = {};
  packets[1] = {};
  cursor = Start;
  extra = {};
}
API const char *assemble_edit(unsigned i, const char *text) {
  if (i >= 2)
    return "Unknown slot";
  packets[i] = {};
  if (!text || std::strlen(text) > 8192)
    return "Draft exceeds 8192 source bytes";
  message = compile(text, i ? 4 : 1, packets[i]);
  return message.c_str();
}
API const uint8_t *image_bytes(unsigned i) { return i < 2 ? packets[i].bytes : nullptr; }
API const char *stage_edit(unsigned mask) {
  auto before = footprint::used;
  footprint::peak = before;
  auto result = session->live->stage(mask, packets, packets + 1);
  stagedBytes = footprint::used > before ? footprint::used - before : 0;
  peakBytes = footprint::peak - baseline;
  return result;
}
API const char *schedule_edit(unsigned at, unsigned how, int undo) {
  if (at < cursor)
    return "Boundary already passed";
  return session->live->arm(at, Policy(how), undo);
}
API void cancel_edit() { session->live->discard(); }
API void note(int key, int velocity) {
  if (key >= 0 && key < 128 && velocity >= 0 && velocity < 128)
    extra.add({0, velocity ? E::On : E::Off, 1, 1, key, velocity});
}
API const Sample *audio_block(int score) {
  if (score)
    extra.score(cursor);
  auto before = footprint::calls + footprint::releases;
  auto ok = session->live->process(cursor, extra.span(), output);
  heapOps += footprint::calls + footprint::releases - before;
  extra.n = 0;
  if (!ok)
    return nullptr;
  cursor += N;
  static_assert(sizeof(output) == 2 * N * sizeof(Sample));
  return output.dry;
}
API unsigned read_edit(unsigned n) {
  const auto &live = *session->live;
  const auto &m = live.meter;
  switch (n) {
  case 0:
    return cursor;
  case 1:
    return unsigned(live.state());
  case 2:
    return live.ids[0];
  case 3:
    return live.ids[1];
  case 4:
    return tag(packets[0]);
  case 5:
    return tag(packets[1]);
  case 6:
    return packets[0].size;
  case 7:
    return packets[1].size;
  case 8:
    return live.staged();
  case 9:
    return live.compatible();
  case 10:
    return live.boundary;
  case 11:
    return m.applied;
  case 12:
    return m.committedAt;
  case 13:
    return live.canUndo();
  case 14:
    return std::popcount(m.inherited | m.fxOwners);
  case 15:
    return m.rendering;
  case 16:
    return m.oldFx;
  case 17:
    return m.rolledBack;
  case 19:
    return stagedBytes;
  case 20:
    return peakBytes;
  case 21:
    return heapOps;
  case 22:
    return activeBytes;
  case 23:
    return sizeof(band::Transfer);
  case 24:
    return footprint::used - baseline;
  case 18: {
    unsigned n = 0;
    for (auto &part : session->rack.parts)
      n += !part.asleep;
    return n;
  }
  }
  return 0;
}

// Short independent listening strips. Same held-note probe and same direct
// loader as trial.cpp. Never install a reference or a cold swap in the live rack.
API const Sample *hold_test(unsigned how) {
  constexpr unsigned length = 1200 * N;
  static Sample samples[length];
  if (how > Cold)
    return nullptr;
  Host h;
  band::Transfer a;
  if (!compile(presets[1], 1, a).empty())
    return nullptr;
  if (how < Cold && (h.live->stage(Synth, &a, nullptr) || h.live->arm(Cue, Policy(how))))
    return nullptr;
  for (unsigned offset = 0; offset < length; offset += N) {
    auto frame = Start + offset;
    List notes;
    notes.held(frame);
    if (frame == Cue && how == Cold && !bind(h.rack, h.fx, a, h.live->ids[0]))
      return nullptr;
    Output y;
    if (!h.live->process(frame, notes.span(), y))
      return nullptr;
    std::copy_n(y.dry, N, samples + offset);
  }
  return samples;
}
