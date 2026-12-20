// Text adapter for reproducible native traces and the browser. The firmware
// uses mini::Performance directly and does not need streams or the browser adapter.
#include "night.hpp"
#include <iostream>
#include <optional>
#include <sstream>
#include <vector>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define EXPORTED EMSCRIPTEN_KEEPALIVE
#else
#define EXPORTED
#endif

namespace {
using namespace night;
Sequencer song;
CueTrack cues;
std::optional<Deck> owner;
std::vector<Output> midi;
std::vector<CueOutput> controls;
std::vector<PlayedBar> bars;
std::vector<Frame> clocks;
std::vector<Notice> notices;
std::optional<TakeRow> previous;
Window accepted{};
std::string response;

void message(std::ostream &o, Midi m) {
  o << int(m.status) << ',' << int(m.a) << ',' << int(m.b) << ',' << int(m.source);
}
template <typename V, typename F> void list(std::ostream &o, const V &v, F write) {
  bool comma = false;
  o << '[';
  for (auto &x : v) {
    if (comma) o << ',';
    write(x);
    comma = true;
  }
  o << ']';
}
void settings(std::ostream &o, const Settings &s) {
  o << "{\"recordStart\":\"" << (s.start == RecordStart::Play ? "play" : "firstNote")
    << "\",\"follow\":" << s.follow << ",\"remote\":" << s.remote << ",\"send\":" << s.transmit
    << ",\"monitor\":" << s.monitor << ",\"record\":" << s.record << "}";
}
void snapshot(std::ostream &o, Result r) {
  const auto a = owner->read();
  const auto &t = a.transport;
  const auto w = owner->inspect();
  auto h = song.head(1);
  o << "{\"result\":" << int(r.status) << ",\"id\":" << r.id << ",\"settings\":";
  settings(o, a.settings);
  o << ",\"revision\":" << a.revision << ",\"frame\":" << t.frame << ",\"tick\":" << t.position
    << ",\"bpm\":" << t.milliBpm << ",\"running\":" << int(t.playing) << ",\"clock\":" << int(t.clock)
    << ",\"armed\":" << a.armed.track << ",\"slot\":" << a.armed.slot << ",\"recording\":" << t.recorder
    << ",\"panic\":" << int(a.panic) << ",\"halo\":" << h.slot << ",\"pending\":" << h.pending
    << ",\"window\":" << int(w.status) << ",\"lost\":" << w.lost << ",\"available\":" << w.rows
    << ",\"savedRows\":" << owner->kept.size() << ",\"voices\":" << song.voices() << ",\"midi\":";
  list(o, midi, [&](auto &e) {
    o << '[' << e.frame << ',' << int(e.track) << ',';
    message(o, e.midi);
    o << ',' << int(e.port) << ']';
  });
  o << ",\"cues\":";
  list(o, controls,
       [&](auto &c) { o << '[' << c.frame << ',' << int(c.kind) << ',' << c.value << ']'; });
  o << ",\"bars\":";
  list(o, bars, [&](auto &b) { o << '[' << b.frame << ',' << b.position << ',' << b.index << ']'; });
  o << ",\"pulses\":";
  list(o, clocks, [&](auto f) { o << '[' << f << ',' << a.settings.transmit << ']'; });
  o << ",\"notices\":";
  list(o, notices, [&](auto &n) {
    o << '[' << n.frame << ',' << n.result.id << ',' << int(n.result.status) << ']';
  });
  o << ",\"rows\":[";
  bool comma = false;
  for (int i = 0; i < song.rows(); ++i) {
    Row row;
    if (!song.row(i, row) || row.target.track != target) continue;
    if (comma) o << ',';
    o << '[' << row.event.at << ',';
    message(o, row.event.midi);
    o << ',' << row.pass << ']';
    comma = true;
  }
  o << ']';
}
void take(std::ostream &o) {
  const auto &opening = owner->opening;
  o << ",\"opening\":{\"milliBpm\":" << opening.milliBpm << ",\"settings\":";
  settings(o, opening.settings);
  o << ",\"pedal\":";
  list(o, opening.pedal, [&](Ports v) { o << v; });
  o << ",\"programPlusOne\":";
  list(o, opening.program, [&](int pc) { o << pc; });
  o << ",\"held\":[";
  for (size_t i = 0; i < opening.held.count; ++i) {
    auto &key = opening.held.keys[i];
    if (i) o << ',';
    o << '[' << key.frame << ',';
    message(o, key.midi);
    o << ',' << int(key.track) << ',' << int(key.port) << ']';
  }
  o << "]},\"startFrame\":" << accepted.begin.frame << ",\"barFrames\":";
  list(o, accepted.offsets, [&](Frame f) { o << f; });
  o << ",\"length\":" << owner->kept.length() << ",\"take\":[";
  for (size_t i = 0; i < owner->kept.size(); ++i) {
    const auto &r = *owner->kept.row(i);
    const auto &g = r.event;
    if (i) o << ',';
    o << '[' << r.id << ',' << g.frame << ',' << g.tick << ',' << int(g.track) << ',';
    message(o, g.message);
    o << ',' << int(g.port) << ',' << (g.direct ? int(g.kind) : -1) << ',' << g.value << ']';
  }
  o << ']';
}
bool boot(bool band) {
  owner.reset();
  accepted = {};
  previous.reset();
  if (!night::load(song, cues)) return false;
  Sink s{nullptr,
         [](void *, const Output &x) { midi.push_back(x); },
         [](void *, Notice n) { notices.push_back(n); },
         [](void *, const CueOutput &x) { controls.push_back(x); },
         [](void *, const PlayedBar &x) { bars.push_back(x); },
         [](void *, Frame f) { clocks.push_back(f); }};
  owner.emplace(song, musical, s, band);
  return true;
}
Result execute(const std::string &op, std::istream &in) {
  const Result invalid{Status::Invalid};
  int a, b, c, d, e, f;
  if (op == "boot" && in >> a) return boot(a != 0) ? Result{} : invalid;
  auto &deck = *owner;
  if (op == "read" || op == "take") return {};
  if (op == "play") return deck.play();
  if (op == "stop") {
    deck.stop();
    return {};
  }
  if (op == "panic") {
    deck.panic();
    return {};
  }
  if (op == "resume") {
    deck.resumeInput();
    return {};
  }
  if (op == "one") return deck.one();
  if (op == "record") return deck.record(target);
  if (op == "undo") return song.undo({target, 0});
  if (op == "scene" && in >> a) return deck.scene(a);
  if (op == "advance" && in >> a && a >= 0 && a <= 2000000) {
    unsigned width = 0;
    if (in >> width && width == 0) return invalid;
    while (width && unsigned(a) > width) {
      song.advance(width);
      a -= width;
    }
    song.advance(a);
    return {};
  }
  if (op == "midi" && in >> a >> b >> c >> d && unsigned(a) < 16 && b >= 128 && b <= 255 &&
      unsigned(c) < 128 && unsigned(d) < 128)
    return deck.input({uint8_t(b), uint8_t(c), uint8_t(d), uint8_t(a)});
  if (op == "settings" && in >> a >> b >> c >> d >> e >> f && unsigned(a) < 2 && unsigned(d) < 65536 &&
      unsigned(e) < 65536 && unsigned(f) < 65536)
    return deck.configure({RecordStart(a), b, c, Ports(d), Ports(e), Ports(f)});
  if (op == "keep") {
    auto w = deck.keepEight();
    if (w.status == Recovery::Ready) {
      accepted = w;
      previous.reset();
      return {};
    }
    return {w.status == Recovery::TooShort ? Status::TooShort
            : w.status == Recovery::Full   ? Status::Full
                                           : Status::HistoryLost};
  }
  if (op == "gap") {
    deck.missing();
    return {};
  }
  if (op == "move" && in >> a >> b && b >= 0) {
    for (size_t i = 0; i < deck.kept.size(); ++i) {
      auto row = *deck.kept.row(i);
      if (row.id != unsigned(a)) continue;
      auto g = row.event;
      g.frame = b;
      auto result = deck.kept.update(row.id, g);
      if (result) previous = row;
      return result;
    }
  }
  if (op == "revert" && previous) {
    auto result = deck.kept.update(previous->id, previous->event);
    if (result) previous.reset();
    return result;
  }
  return invalid;
}
} // namespace

extern "C" EXPORTED const char *run(const char *line) {
  midi.clear();
  controls.clear();
  bars.clear();
  clocks.clear();
  notices.clear();
  if (!owner && !boot(false)) return "{\"error\":\"invalid SQC1\"}";
  std::istringstream in(line);
  std::string op;
  in >> op;
  const auto result = execute(op, in);
  std::ostringstream o;
  snapshot(o, result);
  if (op == "take" || op == "keep" || op == "move" || op == "revert") take(o);
  o << '}';
  response = o.str();
  return response.c_str();
}
#ifndef __EMSCRIPTEN__
int main() {
  std::string line;
  while (std::getline(std::cin, line))
    std::cout << run(line.c_str()) << '\n';
}
#endif
