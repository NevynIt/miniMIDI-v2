#include "patchbay/studio.hpp"
#include <emscripten/emscripten.h>
#include <algorithm>
using namespace studio;
static Panel panel;
extern "C" {
#define WEB EMSCRIPTEN_KEEPALIVE
WEB int pb_command(int op, int a, int b, int c) { return int(panel.command(op, a, b, c)); }
WEB void pb_edit() { panel.edit(); }
WEB int pb_connect(int from, int to, int raw) {
  if (!panel.wiring || unsigned(from) >= Jacks || unsigned(to) >= Jacks)
    return int(Error::port);
  return int(panel.wiring->set({Id(from), Id(to), bool(raw)}, true));
}
WEB int pb_online(int p, int on) {
  if (!panel.wiring || unsigned(p) >= Jacks)
    return int(Error::port);
  return int(panel.wiring->online(p, on));
}
WEB int pb_insert(int p, int slot, int type, float param, int bypass) {
  if (unsigned(p) >= Jacks)
    return int(Error::port);
  return int(panel.insert(Id(p), slot, type, param, bypass));
}
WEB int pb_submit() { return int(panel.apply()); }
WEB int pb_state(int a, int b, int dry) {
  return int(panel.engine.state({Id(a), Id(b), bool(dry)}, true));
}
WEB const char *pb_name(int p) { return name(p); }
WEB int pb_port(int p) {
  if (unsigned(p) >= Jacks)
    return -1;
  auto &j = panel.engine.portInfo(p);
  return int(j.kind) * 2 + int(j.side);
}
WEB float *pb_render(int n) {
  panel.render(n);
  return &panel.stream[0][0];
}
WEB float *pb_clip() { return panel.clip; }
WEB int pb_count() { return Jacks; }
WEB float *pb_snapshot() {
  static float data[17 + Jacks * 2];
  data[16 + 2 * Jacks] = panel.silenceRequests;
  auto &s = panel.engine.stats();
  data[0] = s.ticks;
  data[1] = s.frames;
  data[2] = s.dropped + panel.rejectedNotes;
  data[3] = s.highWater;
  data[4] = s.revision;
  data[5] = panel.engine.delays();
  data[6] = panel.playing ? panel.step : -1;
  data[7] = panel.capturing;
  data[8] = panel.takeCount;
  data[9] = panel.replaying;
  data[10] = panel.engine.muted();
  data[11] = panel.size;
  data[12] = s.copies;
  data[13] = s.merged;
  data[14] = panel.playing;
  data[15] = s.overruns;
  for (Id p = 0; p < Jacks; ++p) {
    data[16 + p] = panel.tap[p].peak;
    data[16 + Jacks + p] = panel.tap[p].events;
  }
  return data;
}
WEB unsigned pb_total() { return panel.historyCount; }
WEB uint32_t *pb_log(unsigned start, unsigned length) {
  static uint32_t log[512 * 6];
  length = std::min(length, 512u);
  for (unsigned i = 0; i < length; ++i) {
    auto &l = panel.history[(start + i) % 512];
    auto p = log + i * 6;
    p[0] = l.time;
    p[1] = l.port;
    p[2] = l.event.status;
    p[3] = l.event.a;
    p[4] = l.event.b;
    p[5] = (uint32_t(l.event.cable) << 8) | l.event.origin;
  }
  return log;
}
}
