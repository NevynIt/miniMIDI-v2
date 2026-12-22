#include "panel.hpp"
#include <emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
using namespace live;
static Panel p;
static int16_t pcm[4096];
API const uint8_t *keyLights(int cable) {
  static uint8_t lights[73];
  p.keyLights(lights, cable);
  return lights;
}
API void init() { p.init(); }
API void input(int source, int status, int n, int v) {
  p.event(source, status, n, v);
}
API void resetKeys() { p.lost(); }
API void page(int next) { p.setPage(next); }
API void tempo(int bpm) {
  p.m.song.tempo = std::clamp(bpm, 50, 200);
  p.m.seq.tempo(p.m.song.tempo * 1000);
}
API void turn(int i, int delta) { p.turn(i, std::clamp(delta, -127, 127)); }
API int led(int i) { return unsigned(i) < 55 ? p.lamp(i) : 0; }
API void brightness(int mode) { p.setBrightness(mode); }
API char *roleRecord() {
  static char record[70];
  return record;
}
API int loadRoles() {
  DrumRoles next;
  if (!next.read({roleRecord(), 70}))
    return -1;
  return p.m.configure(next);
}
API int16_t *render(int blocks) {
  for (int i = 0; i < std::clamp(blocks, 0, 32); i++)
    p.m.render(pcm + 128 * i, 64);
  return pcm;
}
API Snapshot *saves() { return p.files; }
API int stride() { return sizeof(Snapshot); }
API int oldStride() { return Snapshot::oldPayload() + 4; }
API int validate(int i) {
  if (unsigned(i) >= 8)
    return 0;
  if (p.files[i].restore())
    return 1;
  p.files[i] = Snapshot{};
  return 0;
}
API int state(int field, int i) {
  auto &m = p.m;
  auto &s = m.song;
  i = limit(i, 7);
  const int values[] = {p.page,
                        p.previous,
                        p.mode,
                        p.bank,
                        p.t,
                        p.row,
                        p.visibleBeat(),
                        p.pattern,
                        p.routeType,
                        p.drumMode,
                        p.action,
                        p.confirm,
                        p.shift,
                        m.seq.transport().playing,
                        m.recording,
                        s.master,
                        s.tempo,
                        m.monitor,
                        p.saveVersion,
                        p.saveIndex,
                        m.armed,
                        m.panic,
                        int(m.seq.transport().position / mini::step % 32),
                        s.kit,
                        p.layerPad,
                        p.slot,
                        p.copyKind,
                        s.strip[i].volume,
                        s.strip[i].pan,
                        s.strip[i].x,
                        s.strip[i].y,
                        s.strip[i].program,
                        s.strip[i].tone,
                        s.strip[i].attack,
                        s.strip[i].release,
                        s.slot[i],
                        s.stopped[i],
                        s.strip[i].mute,
                        s.strip[i].solo,
                        int(m.drops),
                        p.occupied,
                        p.clipLamp(i),
                        m.seq.head(i).pending,
                        m.seq.head(i).slot,
                        p.keyTarget(),
                        p.brightness};
  return unsigned(field) < sizeof values / sizeof *values ? values[field] : 0;
}
API const char *text(int i) {
  return i == 8 ? p.name : i == 9 ? p.msg : p.files[limit(i, 7)].name;
}
API int padValue(int i) {
  i = limit(i, 39);
  int c = i % 8, r = i / 8;
  if (p.isStep(i)) {
    auto a = p.stepAt(i);
    auto pitch =
        p.stepTarget(i).track ? a.key : p.m.roles.role(p.m.song.kit, a.key);
    return a.vel ? pitch * 128 + a.vel : 0;
  }
  if (p.page == Play && r) {
    auto a = p.hit(i);
    return a.index * 128 + a.velocity;
  }
  if (p.page <= Mixer || p.page == FX) {
    auto &a = p.routeType ? p.m.song.audio : p.m.song.midi;
    return int(a.connected(r, c)) + 2 * int(a.original(r, c)) +
           4 * a.source[p.routeType ? c : r] + 32 * a.sink[p.routeType ? r : c];
  }
  if (p.page == Name)
    return apc::files::layout[coord(i)];
  return 0;
}
API void mainLevel(int v) { p.m.song.master = limit(v); }
API void selectTrack(int t) { p.focus(limit(t, 7)); }
API void monitor(int r) { p.m.monitor = limit(r, 2); }
API int scope(int r, int t, int input) {
  if (unsigned(t) >= 8 || unsigned(r) >= 5)
    return 0;
  auto &a = p.routeType ? p.m.song.audio : p.m.song.midi;
  int count = 0;
  for (int y = 0; y < 5; y++)
    for (int x = 0; x < 8; x++) {
      if ((input ? (p.routeType ? x == t : y == r)
                 : (p.routeType ? y == r : x == t)) &&
          a.connected(y, x) && (!input || !a.original(y, x)))
        ++count;
    }
  return count;
}

API int populated(int track) {
  if (unsigned(track) >= 8)
    return 0;
  for (int r = 0; r < 5; r++)
    if (p.hasNotes(track, r))
      return 1;
  return 0;
}
