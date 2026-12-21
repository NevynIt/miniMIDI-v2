// Text boundary for the test runner and offline page. Never linked on Pico.
#include "relay.hpp"
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#define EXPORTED EMSCRIPTEN_KEEPALIVE
#else
#define EXPORTED
#endif

namespace {
using namespace relay;
Rig rig;
Recorder memory;
Phrase kept;
bool installed = false;
std::optional<mini::TakeRow> undo;
std::string reply;
constexpr auto bad = R"({"error":"Invalid request"})";
const char *status(mini::Recovery s) {
  switch (s) {
  case mini::Recovery::Ready:
    return "ready";
  case mini::Recovery::TooShort:
    return "short";
  case mini::Recovery::Overwritten:
    return "overwritten";
  case mini::Recovery::Missing:
    return "missing";
  case mini::Recovery::Full:
    return "full";
  }
  return "unknown";
}
void msg(std::ostream &o, mini::Midi m) {
  o << +m.source << ',' << +m.status << ',' << +m.a << ',' << +m.b;
}
template <typename Array> void numbers(std::ostream &o, const Array &v) {
  char sep = '[';
  for (auto x : v) {
    o << sep << +x;
    sep = ',';
  }
  o << ']';
}
void keys(std::ostream &o, const mini::HeldKeys<24> &v) {
  o << '[';
  for (unsigned i = 0; i < v.count; ++i) {
    auto &k = v.keys[i];
    if (i) o << ',';
    o << '[' << k.frame << ',';
    msg(o, k.midi);
    o << ']';
  }
  o << ']';
}
void state(std::ostream &o, const mini::MemoryState &v) {
  o << R"({"held":)";
  keys(o, v.held);
  o << R"(,"sustained":)";
  keys(o, v.sustained);
  o << R"(,"pedals":)";
  numbers(o, v.pedal);
  o << R"(,"programPlusOne":)";
  numbers(o, v.program);
  o << R"(,"complete":)" << v.complete() << '}';
}
const mini::TakeRow *find(unsigned id) {
  for (size_t i = 0; i < kept.take.size(); ++i)
    if (kept.take.row(i)->id == id) return kept.take.row(i);
  return nullptr;
}
std::string phrase() {
  std::ostringstream o;
  o << R"({"format":"memory-1","rate":48000,"ticksPerQuarter":2880000,"start":)"
    << kept.window.begin.frame << R"(,"length":)" << kept.take.length() << R"(,"milliBpm":)"
    << kept.opening.milliBpm << R"(,"barFrames":)";
  numbers(o, kept.window.offsets);
  o << R"(,"opening":)";
  state(o, kept.opening);
  o << R"(,"rows":[)";
  for (size_t i = 0; i < kept.take.size(); ++i) {
    const auto &r = *kept.take.row(i);
    if (i) o << ',';
    o << '[' << r.id << ',' << r.event.frame << ',' << r.event.tick << ',';
    msg(o, r.event.message);
    o << ']';
  }
  o << "]}";
  return o.str();
}
std::string command(const char *text) {
  std::istringstream in(text);
  std::ostringstream o;
  std::string op;
  in >> op;
  if (op == "fixture") {
    // Reconstruct from the immutable test score, never from traffic logs.
    o << '[';
    for (unsigned i = 0; i < score.size; ++i) {
      auto &e = score.events[i];
      if (i) o << ',';
      o << '[' << e.at << ',';
      msg(o, e.midi);
      o << ',' << e.pressure << ']';
    }
    o << ']';
  } else if (op == "run") {
    Config c;
    bool enabled;
    if (!(in >> c.mask[0] >> c.mask[1] >> c.mask[2] >> c.width >> enabled >> c.unplug >> c.pressure >>
          c.control))
      return bad;
    installed = false;
    if (!capture(rig, c, enabled ? &memory : nullptr)) return bad;
    installed = enabled;
    auto w = enabled ? memory.inspect() : mini::Window{mini::Recovery::TooShort};
    auto &p = rig.proof;
    o << R"({"status":")" << (enabled ? status(w.status) : "absent") << R"(","ports":)"
      << rig.patch.ports() << R"(,"capacity":)" << Recorder::capacity << R"(,"written":)"
      << (enabled ? memory.writes() : 0) << R"(,"overwritten":)" << (enabled ? memory.overwritten() : 0)
      << R"(,"wanted":)" << w.rows << R"(,"lost":)" << w.lost << R"(,"stale":)" << p.stale
      << R"(,"revisions":)" << p.revisions << R"(,"hash":)" << p.digest << R"(,"monitor":)";
    numbers(o, p.monitor);
    o << R"(,"accepted":)";
    numbers(o, p.arrived);
    o << '}';
  } else if (op == "keep") {
    if (!installed) return R"({"error":"absent"})";
    auto w = memory.keepEight(kept);
    if (w.status != mini::Recovery::Ready)
      return std::string(R"({"error":")") + status(w.status) + "\"}";
    undo.reset();
    return phrase();
  } else if (op == "read") {
    return phrase();
  } else if (op == "edit" || op == "remove") {
    unsigned id;
    if (!(in >> id)) return bad;
    auto row = find(id);
    if (!row) return bad;
    auto previous = *row;
    if (op == "edit") {
      auto g = row->event;
      unsigned a, b;
      if (!(in >> g.frame >> a >> b) || a > 127 || b > 127) return bad;
      g.message.a = uint8_t(a);
      g.message.b = uint8_t(b);
      if (!kept.take.update(id, g)) return bad;
    } else if (!kept.take.erase(id))
      return bad;
    undo = previous;
    return phrase();
  } else if (op == "undo") {
    if (!undo) return bad;
    const auto &r = *undo;
    auto result = find(r.id) ? kept.take.update(r.id, r.event) : kept.take.add(r.event, r.id);
    if (!result) return bad;
    undo.reset();
    return phrase();
  } else if (op == "play") {
    unsigned width;
    if (!(in >> width) || !width || width > 4096 || !kept.take.length()) return bad;
    auto receiver = kept.opening;
    bool first = true;
    o << R"({"delivered":[)";
    for (mini::Frame f = 0; f < kept.take.length(); f += width) {
      kept.replay(f, f + width, [&](mini::Frame offset, mini::Id id, mini::Midi m) {
        if (!first) o << ',';
        first = false;
        o << '[' << f + offset << ',' << id << ',';
        msg(o, m);
        o << ']';
        receiver.observe(mini::Gesture::midi(
            {kept.window.begin.frame + f + offset, 0, m, mini::Port::Direct, 0, id}));
      });
    }
    o << R"(],"end":)";
    state(o, receiver);
    o << '}';
  } else
    return bad;
  return o.str();
}
} // namespace
extern "C" EXPORTED const char *run(const char *text) {
  reply = command(text);
  return reply.c_str();
}
#ifndef __EMSCRIPTEN__
int main() {
  std::string line;
  while (std::getline(std::cin, line))
    std::cout << run(line.c_str()) << '\n';
}
#endif
