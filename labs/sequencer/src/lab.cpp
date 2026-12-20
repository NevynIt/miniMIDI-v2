// Text and JSON belong to the desktop/browser adapter. No parser or strings in the player.
#include "grooves.hpp"
#include "mini/sequencer.hpp"
#include "../r04/desktop.hpp"
#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define EXPORT
#endif
namespace {
using namespace mini;
std::vector<Output> outputs;
std::vector<Notice> notices;
struct Change {
  size_t before; // number of MIDI outputs already handed off in this call
  CueOutput cue;
};
std::vector<Change> changes;
CueTrack sheet;
bool printArp = false, clipped = false;
Sequencer s({nullptr,
             [](void *, const Output &o) {
               if (outputs.size() < 32768)
                 outputs.push_back(o);
               else
                 clipped = true;
               // The monitor adapter chooses this single record route. Record cannot emit or
               // modify the transport. Tap here to retain the original sub-window timestamp.
               if (printArp && o.port == Port::Arp) s.input(Input::Record, o.midi, o.track);
             },
             [](void *, Notice n) {
               if (notices.size() < 1024) notices.push_back(n);
             },
             [](void *, const CueOutput &cue) {
               if (changes.size() < 32768)
                 changes.push_back({outputs.size(), cue});
               else
                 clipped = true;
             }});
std::string json;
void number(int64_t v) {
  char buf[32];
  auto *p = buf + sizeof buf;
  uint64_t n = v < 0 ? -v : v;
  do {
    *--p = char('0' + n % 10);
    n /= 10;
  } while (n);
  if (v < 0) *--p = '-';
  json.append(p, buf + sizeof buf);
}
template <typename... T> void list(T... values) {
  if (json.back() == ']') json += ',';
  json += '[';
  int i = 0;
  ((json += (i++ ? "," : ""), number(int64_t(values))), ...);
  json += ']';
}
void push(int64_t v) {
  json.pop_back();
  json += ',';
  number(v);
  json += ']';
}
void detail() {
  if (s.cues()) {
    json += ",\"span\":";
    list(sheet.length(), sheet.loops(), sheet.points(), CueTrack::maxPoints, CueTrack::maxCues);
    json += ",\"cues\":[";
    for (int i = 0; i < sheet.rows(); ++i) {
      CueRow r;
      sheet.row(i, r);
      const auto &c = r.cue;
      list(r.id, c.at, c.kind, c.target, c.value, c.duration, c.endValue, c.intervals);
    }
    json += ']';
  }
  json += ",\"rows\":[";
  for (int i = 0; i < s.rows(); ++i) {
    Row r;
    s.row(i, r);
    auto &e = r.event;
    auto m = e.midi;
    list(r.id, r.target.track, r.target.slot, e.at, e.gate, m.status, m.a, m.b, m.source, e.chance,
         e.repeats, e.every, r.pass);
  }
  json += "],\"mix\":[";
  for (int i = 0; i < tracks; i++) {
    auto m = s.mix(i);
    list(m.transpose, m.velocity, m.swing, m.speed, m.direction, m.mute, m.solo, m.echoes, m.delay);
  }
  json += "],\"patterns\":[";
  for (int i = 0; i < tracks; i++)
    for (int j = 0; j < slots; j++) {
      auto p = s.pattern({i, j});
      auto &c = p.curve;
      list(p.length, p.loop, p.freeFrames, c.cc, c.channel, c.enabled, c.linear);
      for (int v : c.values)
        push(v);
    }
  json += "],\"scenes\":[";
  for (int i = 0; i < slots; i++) {
    auto a = s.scene(i);
    list(a.slots[0]);
    for (int j = 1; j < tracks; j++)
      push(a.slots[j]);
  }
  json += "],\"passes\":[";
  for (int i = 0; i < s.passes(); i++) {
    Pass p;
    s.pass(i, p);
    list(p.id, p.group, p.target.track, p.target.slot, p.muted);
  }
  json += "],\"arp\":";
  auto a = s.arp();
  list(a.interval, a.gate, a.octaves, a.order, a.latch);
}
const char *snapshot(Result r, int mode) {
  auto t = s.transport();
  auto a = s.stats();
  json.clear();
  json = "{\"result\":";
  list(r.status, r.id);
  json += ",\"time\":";
  list(t.frame, t.position, t.milliBpm, t.playing, t.paused, t.clock, t.recorder, t.freeTake, t.seed,
       t.run);
  json += ",\"stats\":";
  list(a.emitted, a.rejected, a.overflow, a.late, a.cancelled, a.historyWraps, a.peakQueue,
       a.peakVoices, a.peakRows, a.peakBurst, a.maxLate, s.rows(), s.passes(), sizeof(s));
  json += ",\"out\":[";
  for (auto &o : outputs)
    list(o.frame, o.position, o.track, o.port, o.midi.status, o.midi.a, o.midi.b, o.midi.source, o.id);
  if (s.cues()) {
    json += "],\"changes\":[";
    for (const auto &event : changes) {
      const auto &c = event.cue;
      list(event.before, c.frame, c.at, c.id, c.kind, c.target, c.value);
    }
  }
  json += "],\"notices\":[";
  for (auto &n : notices)
    list(n.frame, n.result.status, n.result.id);
  json += "],\"heads\":[";
  for (int tr = 0; tr < tracks; tr++) {
    auto h = s.head(tr);
    Preview p{};
    bool has = s.preview(tr, p);
    list(h.slot, h.enabled, h.position, h.lap, h.pending, has ? p.distance : -1, p.midi.status,
         p.midi.a, p.midi.b, p.id, h.index);
    for (int j = 0; j < h.count; j++)
      push(h.chain[j]);
  }
  json += "],\"voices\":[";
  for (int i = 0; i < s.voices(); i++) {
    Voice v;
    s.voice(i, v);
    list(v.track, v.port, v.id, v.midi.status, v.midi.a, v.midi.b, v.midi.source);
  }
  json += "],\"due\":[";
  for (int i = 0; i < s.scheduled(); i++) {
    Scheduled p;
    s.scheduled(i, p);
    list(p.remaining, p.track, p.port, p.midi.status, p.midi.a, p.midi.b, p.id);
  }
  json += "],\"pending\":[";
  for (int i = 0; i < s.pending(); i++) {
    Pending p;
    s.pending(i, p);
    auto q = p.request;
    list(q.id, q.op, q.target.track, q.target.slot, p.at, q.frame);
  }
  json += ']';
  if (clipped) json += ",\"clipped\":true";
  if (mode) detail();
  json += '}';
  return json.c_str();
}
Result apply(const char *line) {
  constexpr Result bad{Status::Invalid};
  if (!std::strncmp(line, "unpack ", 7)) {
    if (!desktop::restore(s, sheet, line + 7)) return bad;
    printArp = false;
    return {};
  }
  char op[20]{};
  int n = 0;
  while (*line && *line != ' ' && n < 19)
    op[n++] = *line++;
  int x[32]{};
  n = 0;
  while (*line) {
    while (*line == ' ')
      line++;
    if (!*line) break;
    if (n >= 32) return bad;
    char *end = nullptr;
    long long v = std::strtoll(line, &end, 10);
    if (end == line || v > INT_MAX || v < INT_MIN) return bad;
    x[n++] = int(v);
    line = end;
  }
  auto is = [&](const char *name) { return !std::strcmp(op, name); };
  int tr = x[0];
  Target a{tr, x[1]};
  auto midi = [&](int i) {
    return Midi{uint8_t(x[i]), uint8_t(x[i + 1]), uint8_t(x[i + 2]), uint8_t(x[i + 3])};
  };
  if (is("state")) return {};
  if (is("cues")) {
    if (n != 2 || unsigned(x[1]) > 1) return bad;
    if (!s.cues()) sheet.clear();
    const auto r = sheet.span(tr, x[1]);
    if (r) s.bind(&sheet);
    return r;
  }
  if (is("cue")) {
    if (!s.cues() || (n != 5 && n != 8) || tr < 0 || unsigned(x[2]) > unsigned(CueKind::Parameter))
      return bad;
    Cue c{x[1], CueKind(x[2]), x[3], x[4], x[5], x[6], x[7]};
    return tr ? sheet.update(tr, c) : sheet.add(c);
  }
  if (is("uncue")) return s.cues() && n == 1 && tr > 0 ? sheet.erase(tr) : bad;
  if (is("load")) {
    if (tr < 0 || tr > 5) return bad;
    printArp = false;
    demo::load(s, tr, n > 1 ? x[1] : 71);
  } else if (is("route")) {
    printArp = tr == 1;
  } else if (is("advance")) {
    if (n != 1 || tr < 0 || tr > hz * 60) return bad;
    s.advance(tr);
  } else if (is("step"))
    s.advanceStep();
  else if (is("play"))
    s.play();
  else if (is("pause"))
    s.pause();
  else if (is("stop"))
    s.stop();
  else if (is("panic"))
    s.panic();
  else if (is("one"))
    s.markOne();
  else if (is("tempo"))
    return s.tempo(tr);
  else if (is("seek"))
    return s.seek(Tick(tr) * step + (n > 1 ? x[1] : 0));
  else if (is("capture"))
    return s.capture(a, n < 3 || x[2]);
  else if (is("free"))
    return s.beginFree(a);
  else if (is("close"))
    return s.closeFree();
  else if (is("beats"))
    return s.beats(a, x[2], x[3]);
  else if (is("dub"))
    return s.overdub(tr);
  else if (is("end"))
    s.endTake();
  else if (is("undo"))
    return s.undo(a);
  else if (is("pass"))
    return s.mutePass(tr, x[1]);
  else if (is("clear"))
    return s.clear(a);
  else if (is("copy"))
    return s.copy(a, {x[2], x[3]});
  else if (is("vary")) {
    if (unsigned(tr) >= tracks || unsigned(x[1]) >= slots || s.transport().recorder == tr) return bad;
    demo::vary(s, a, x[2]);
  } else if (is("erase"))
    return s.erase(tr);
  else if (is("put") || is("edit")) {
    if (n < 7) return bad;
    Event e{x[2], x[3], midi(4), n > 8 ? x[8] : 100, n > 9 ? x[9] : 1, n > 10 ? x[10] : 1};
    return is("put") ? s.add(a, e) : s.update(tr, e);
  } else if (is("length")) {
    auto p = s.pattern(a);
    if (p.freeFrames && p.length != x[2]) return bad;
    p.length = x[2];
    p.loop = x[3];
    return s.pattern(a, p);
  } else if (is("curve")) {
    auto p = s.pattern(a);
    auto &c = p.curve;
    c.cc = x[2];
    c.channel = x[3];
    c.enabled = x[4];
    c.linear = x[5];
    if (n != 22) return bad;
    for (int i = 0; i < 16; ++i)
      c.values[i] = x[6 + i];
    return s.pattern(a, p);
  } else if (is("mix"))
    return s.mix(tr, {x[1], x[2], x[3], x[4], Direction(x[5]), bool(x[6]), bool(x[7]), x[8], x[9]});
  else if (is("arp"))
    return s.arp({x[0], x[1], x[2], Order(x[3]), bool(x[4])});
  else if (is("chain"))
    return s.chain(tr, x + 1, n - 1);
  else if (is("scene")) {
    if (n != tracks + 1) return bad;
    Scene sc;
    std::copy_n(x + 1, tracks, sc.slots);
    return s.scene(tr, sc);
  } else if (is("request")) {
    if (n < 4 || x[4] < 0) return bad;
    return s.request({Op(x[0]),
                      {x[1], x[2]},
                      When(x[3]),
                      s.transport().frame + Frame(x[4]),
                      midi(5),
                      Id(x[9]),
                      x[10]});
  } else if (is("cancel"))
    return s.cancel(tr);
  else if (is("in"))
    return s.input(Input(tr), midi(2), x[1]);
  else
    return bad;
  return {};
}
} // namespace
extern "C" EXPORT const char *run(const char *line, int mode) {
  clipped = false;
  outputs.clear();
  notices.clear();
  changes.clear();
  if (!std::strcmp(line, "pack")) {
    desktop::hex.clear();
    if (!score::save(s, desktop::append)) return snapshot({Status::Invalid}, mode);
    json = "{\"result\":[0,0],\"hex\":\"" + desktop::hex + "\"}";
    return json.c_str();
  }
  auto r = apply(line);
  if (mode < 0) return "";
  return snapshot(r, mode);
}
#ifndef __EMSCRIPTEN__
#include <iostream>
int main() {
  std::string line;
  while (std::getline(std::cin, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::cout << run(line.c_str(), 1) << '\n';
  }
}
#endif
