// Text bridge for the native and WebAssembly experiment only.
#include "../r04/desktop.hpp"
#include "inputs.hpp"
#include "rack.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
#include <sstream>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define EXPORT
#endif

namespace {
using namespace afterimage;
constexpr Frame cut = 96000, end = 979200, request = end + 28800;
size_t readAt;
bool readScore(void *dst, unsigned n) {
  if (readAt + n > sizeof(glasshouse)) return false;
  std::memcpy(dst, glasshouse + readAt, n);
  readAt += n;
  return true;
}
void require(bool ok) {
  if (!ok) std::abort(); // a broken built-in fixture
}

// Only the test adapter retains a reference trace. Recovery cannot read it.
struct Session {
  History history;
  Rack live, atEnd;
  bool omit = false;
  std::array<Gesture, 96> reference;
  size_t deliveries = 0;
  void hear(Gesture g) {
    require(history.push(g));
    live.accept(g);
    require(deliveries < reference.size());
    reference[deliveries++] = g;
  }
  static void midi(void *p, const Output &o) { static_cast<Session *>(p)->hear(Gesture::midi(o)); }
  static void cue(void *p, const CueOutput &o) { static_cast<Session *>(p)->hear(Gesture::cue(o, 0)); }
  static void mark(void *p, const PlayedBar &b) {
    auto &session = *static_cast<Session *>(p);
    if (session.omit && b.index == 5) return;
    if (b.index == 9) session.atEnd = session.live;
    session.history.boundary(b, session.live, session.live.complete());
  }
  Sequencer player{{this, midi, nullptr, cue, mark}};
  CueTrack track;
  void perform(const std::string &mode, Frame block) {
    readAt = 0;
    require(score::load(player, track, readScore) && readAt == sizeof(glasshouse));
    omit = mode == "missing";
    history.begin({0, 0, 0, 120000}, live);
    player.play();
    Frame now = 0;
    auto advance = [&](Frame until) {
      require(until >= now);
      while (now < until) {
        auto n = std::min(block, until - now);
        player.advance(n);
        now += n;
      }
    };
    auto play = [&](Frame frame, int source, int key, int velocity) {
      advance(frame);
      require(bool(player.input(Input::Monitor, Midi::note(key, velocity, 0, source))));
    };
    auto cc = [&](Frame frame, int source, int number, int value) {
      advance(frame);
      require(bool(player.input(Input::Monitor, Midi::cc(number, value, 0, source))));
    };
    // Two D3s, different sources. The bell has a committed echo.
    play(91967, 1, 50, 73);
    advance(cut);
    if (mode == "jump") {
      require(bool(player.seek(8 * bar)));
      advance(cut + 48000);
      return;
    }
    cc(cut, 1, 64, 127); // exactly on the left edge
    play(207439, 1, 50, 0);
    cc(214001, 1, 64, 0);
    cc(knobFrame, 2, 1, knobValue);
    if (mode == "short") return;
    // Two players on the same channel, port and key. Preserve the actual order.
    play(440002, 1, 67, 103);
    play(440002, 2, 67, 51);
    play(451117, 2, 67, 0);
    play(462501, 1, 67, 0);
    for (int i = 0; i < 5; ++i) {
      constexpr int melody[] = {69, 72, 76, 71, 74};
      Frame f = 497019 + Frame(i) * 69197;
      play(f, 1, melody[i], 94 - i * 4);
      play(f + 24133, 1, melody[i], 0);
    }
    advance(813557);
    hear(Gesture::cue({813557, player.transport().position, 0, CueKind::Parameter, 2, -2500}, 3));
    play(960023, 1, 60, 88); // its release falls outside the recovered take
    cc(end, 2, 1, 5);        // exactly on the excluded right edge
    play(end + 1800, 1, 60, 0);
    if (mode == "overflow")
      for (int i = 0; i < 16; ++i)
        cc(end + 2000 + i, 2, 1, i);
    advance(request);
  }
};
struct Saved {
  Frame offsets[9]{};
  Frame start = 0;
  Tick tick = 0;
  Rack rack;
  Tape take;
};
Saved saved;

template <size_t N> void keys(std::ostream &o, const HeldKeys<N> &set) {
  o << "[";
  for (size_t i = 0; i < set.count; ++i) {
    if (i) o << ",";
    const auto &k = set.keys[i];
    o << "[" << k.frame << "," << int(k.midi.status) << "," << int(k.midi.a) << "," << int(k.midi.b)
      << "," << int(k.midi.source) << "," << int(k.track) << "," << int(k.port) << "]";
  }
  o << "]";
}
void state(std::ostream &o, const Rack &r) {
  o << "{\"controls\":[" << r.bpm << "," << r.instrument << "," << r.effect << "," << r.group << ","
    << r.pc[0] << "," << r.pc[1] << "," << r.cc74[0] << "," << r.cc74[1] << "," << r.pan << ","
    << r.colour << "," << r.feedback << "," << r.knob << "," << r.pedal << "],\"held\":";
  keys(o, r.keys);
  o << ",\"guestA\":";
  keys(o, r.guests[0]);
  o << ",\"guestB\":";
  keys(o, r.guests[1]);
  o << "}";
}
void row(std::ostream &o, Id id, const Gesture &g) {
  const auto &m = g.message;
  o << "[" << id << "," << g.frame << "," << g.tick << "," << g.origin << ","
    << (g.direct ? int(g.kind) : -1) << "," << g.target << "," << g.value << "," << int(g.track) << ","
    << int(g.port) << "," << int(m.status) << "," << int(m.a) << "," << int(m.b) << "," << int(m.source)
    << "]";
}
void view(std::ostream &o, const Saved &s) {
  o << "\"start\":" << s.start << ",\"tick\":" << s.tick << ",\"length\":" << s.take.length()
    << ",\"project\":";
  state(o, s.rack);
  o << ",\"offsets\":[";
  for (size_t i = 0; i < 9; ++i)
    o << (i ? "," : "") << s.offsets[i];
  o << "]";
  Rack receiver = s.rack;
  o << ",\"rows\":[";
  bool comma = false;
  s.take.visit(0, s.take.length(), [&](const TakeRow &r) {
    if (comma) o << ",";
    row(o, r.id, r.event);
    comma = true;
  });
  o << "],\"states\":[";
  comma = false;
  s.take.visit(0, s.take.length(), [&](const TakeRow &r) {
    Gesture g = r.event;
    g.frame += s.start;
    receiver.accept(g);
    if (comma) o << ",";
    state(o, receiver);
    comma = true;
  });
  o << "]";
}

// SQC1 projection for normal clocked phrases. Literal MIDI includes the
// already delivered echoes. Source/port provenance lives in the editable log.
bool pack(const Saved &s) {
  Sequencer player;
  CueTrack track;
  if (!track.span(8 * bar, false) || !player.tempo(s.rack.bpm)) return false;
  player.bind(&track);
  // Keep the tap as a single lane. Splitting literal events across tracks
  // would sort a committed bass release behind track 0 at relative frame 249600.
  if (!player.pattern({0, 0}, {8 * bar, false})) return false;
  for (size_t i = 0; i < s.take.size(); ++i) {
    const auto &g = s.take.row(i)->event;
    const Tick at = g.tick - s.tick;
    if (at < 0 || at >= 8 * bar) return false;
    if (g.direct) {
      if (!track.add({at, g.kind, g.target, g.value})) return false;
    } else if (!player.add({0, 0}, {at, 0, g.message}))
      return false;
  }
  desktop::hex.clear();
  return score::save(player, desktop::append);
}
void capture(std::ostream &o, const std::string &mode, Frame block) {
  static const char *names[] = {"ready", "short", "missing", "overwritten", "full"};
  Session session;
  session.perform(mode, block);
  o << "{\"reference\":[";
  for (size_t i = 0; i < session.deliveries; ++i) {
    if (i) o << ",";
    row(o, i + 1, session.reference[i]);
  }
  o << "],\"live\":";
  state(o, session.live);
  if (mode == "jump") {
    o << "}";
    return;
  }
  auto &h = session.history;
  const auto w = h.recover(saved.take, saved.rack);
  o << ",\"status\":\"" << names[int(w.status)] << "\",\"bars\":" << h.completed()
    << ",\"lost\":" << w.lost << ",\"total\":" << w.rows << ",\"evicted\":" << h.overwritten();
  if (w.status == Recovery::Ready) {
    std::copy_n(w.offsets, 9, saved.offsets);
    saved.start = w.begin.frame;
    saved.tick = w.begin.position;
    o << ",";
    view(o, saved);
    o << ",\"atEnd\":";
    state(o, session.atEnd);
    require(pack(saved));
    o << ",\"sqc\":\"" << desktop::hex << "\"";
  }
  o << "}";
}

template <size_t N> bool readKeys(std::istream &in, HeldKeys<N> &set, Frame begin) {
  size_t count;
  if (!(in >> count) || count > N) return false;
  for (size_t i = 0; i < count; ++i) {
    Frame frame;
    unsigned status, key, velocity, source, track, port;
    if (!(in >> frame >> status >> key >> velocity >> source >> track >> port) || frame >= begin ||
        status < 144 || status > 159 || key > 127 || !velocity || velocity > 127 || source > 255 ||
        track >= tracks || port > unsigned(Port::Direct))
      return false;
    set.keys[set.count++] = {frame,
                             {uint8_t(status), uint8_t(key), uint8_t(velocity), uint8_t(source)},
                             uint8_t(track),
                             Port(port)};
  }
  return true;
}
bool readRow(std::istream &in, TakeRow &r) {
  auto &g = r.event;
  int kind;
  unsigned tr, port, status, a, b, source;
  if (!(in >> r.id >> g.frame >> g.tick >> g.origin >> kind >> g.target >> g.value >> tr >> port >>
        status >> a >> b >> source) ||
      kind < -1 || kind > 4 || tr >= tracks || port > unsigned(Port::Cue) || status > 255 || a > 127 ||
      b > 127 || source > 255)
    return false;
  g.direct = kind >= 0;
  g.kind = g.direct ? CueKind(kind) : CueKind::Tempo;
  g.track = uint8_t(tr);
  g.port = Port(port);
  g.message = {uint8_t(status), uint8_t(a), uint8_t(b), uint8_t(source)};
  return g.valid();
}
bool restore(std::istream &in) {
  Saved tmp{};
  auto &r = tmp.rack;
  Frame length;
  if (!(in >> tmp.start >> tmp.tick >> length >> r.bpm >> r.instrument >> r.effect >> r.group >>
        r.pc[0] >> r.pc[1] >> r.cc74[0] >> r.cc74[1] >> r.pan >> r.colour >> r.feedback >> r.knob >>
        r.pedal) ||
      !length || length > UINT64_MAX - tmp.start || r.bpm < 20000 || r.bpm > 300000 ||
      unsigned(r.group) > 1 || !readKeys(in, r.keys, tmp.start) ||
      !readKeys(in, r.guests[0], tmp.start) || !readKeys(in, r.guests[1], tmp.start))
    return false;
  for (size_t i = 0; i < 9; ++i)
    if (!(in >> tmp.offsets[i]) || (i && tmp.offsets[i] <= tmp.offsets[i - 1])) return false;
  if (tmp.offsets[0] || tmp.offsets[8] != length) return false;
  tmp.take.reset(length);
  size_t n;
  if (!(in >> n) || n > capacity) return false;
  for (size_t i = 0; i < n; ++i) {
    TakeRow row{};
    if (!readRow(in, row) || !row.id || !tmp.take.add(row.event, row.id)) return false;
  }
  if (!(in >> std::ws).eof()) return false;
  saved = tmp;
  return true;
}
std::string reply;
} // namespace
extern "C" EXPORT const char *run(const char *text) {
  std::istringstream in(text);
  std::ostringstream o;
  std::string op;
  in >> op;
  if (op == "capture") {
    std::string mode;
    Frame block;
    if (!(in >> mode >> block) || !block) return "{\"error\":true}";
    capture(o, mode, block);
  } else {
    bool ok = false;
    if (op == "restore") ok = restore(in);
    if (op == "edit" || op == "add") {
      TakeRow r{};
      if (readRow(in, r))
        ok = bool(op == "edit" ? saved.take.update(r.id, r.event) : saved.take.add(r.event));
    }
    if (op == "erase") {
      Id id;
      if (in >> id) ok = bool(saved.take.erase(id));
    }
    if (op == "view") ok = saved.take.length() > 0;
    if (!ok) return "{\"error\":true}";
    o << "{";
    view(o, saved);
    o << "}";
  }
  reply = o.str();
  return reply.c_str();
}
#ifndef __EMSCRIPTEN__
int main() {
  std::string cmd;
  while (std::getline(std::cin, cmd))
    std::cout << run(cmd.c_str()) << '\n';
}
#endif
