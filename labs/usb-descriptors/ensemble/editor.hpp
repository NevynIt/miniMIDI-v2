#pragma once
#include "mini/sequencer.hpp"
#include <cstring>

// Serial adapter only. No UI state, parser heap, static scratch space or DSP here.
namespace score {
namespace detail {
struct Reply {
  char *data;
  unsigned capacity, used = 0;
  bool full = false;
  void add(char c) {
    if (used + 1 >= capacity) {
      full = true;
      return;
    }
    data[used++] = c;
    data[used] = 0;
  }
  void text(const char *p) {
    while (*p)
      add(*p++);
  }
  void number(uint32_t value) {
    char digits[10];
    unsigned n = 0;
    do {
      digits[n++] = char('0' + value % 10);
      value /= 10;
    } while (value);
    while (n)
      add(digits[--n]);
  }
  void next(uint32_t value) {
    add(',');
    number(value);
  }
  void result(bool ok) {
    used = 0;
    text(ok ? "OK" : "ERR");
  }
};

struct Line {
  const char *verb;
  unsigned length = 0, count = 0;
  uint32_t v[11]{};
  bool parse() {
    while (verb[length] && verb[length] != ' ')
      ++length;
    auto p = verb + length;
    while (*p) {
      if (*p++ != ' ' || *p < '0' || *p > '9' || count == 11) return false;
      auto &x = v[count++];
      do {
        unsigned digit = *p++ - '0';
        if (x > (UINT32_MAX - digit) / 10) return false;
        x = x * 10 + digit;
      } while (*p >= '0' && *p <= '9');
    }
    return length != 0;
  }
  bool is(const char *name, unsigned n) const {
    return n == count && std::strlen(name) == length && !std::memcmp(verb, name, length);
  }
};

inline void grid(const mini::Sequencer &s, int focus, unsigned page, Reply &out) {
  using namespace mini;
  uint16_t hits[tracks]{}, raw[tracks]{};
  uint8_t active[tracks];
  for (int tr = 0; tr < tracks; ++tr)
    active[tr] = s.head(tr).slot;
  Row r;
  for (int i = 0; s.row(i, r); ++i) {
    const int tr = r.target.track;
    if (r.target.slot != active[tr] || !r.event.midi.on()) continue;
    const unsigned cell = uint32_t(r.event.at) / uint32_t(step) - page * 16;
    if (cell < 16) (r.event.gate ? hits : raw)[tr] |= 1u << cell;
  }
  out.text("{\"lanes\":[");
  for (int tr = 0; tr < tracks; ++tr) {
    auto h = s.head(tr);
    auto p = s.pattern({tr, h.slot});
    if (tr) out.add(',');
    out.add('[');
    out.number(h.slot);
    out.next(h.enabled);
    out.next(uint32_t(h.position) / uint32_t(step));
    out.next(uint32_t(p.length + step - 1) / uint32_t(step));
    out.next(h.pending + 3); // 0 none, 1 stop, 3..5 slots A..C
    out.next(hits[tr]);
    out.next(raw[tr]);
    out.add(']');
  }
  auto m = s.mix(focus);
  out.text("],\"mix\":[");
  out.number(m.transpose + 127);
  out.next(m.swing);
  out.next(m.speed + 1);
  out.next(unsigned(m.direction));
  out.next(m.echoes);
  out.next(m.solo);
  out.text("],\"passes\":[");
  Pass pass;
  bool first = true;
  // Limit replies even if this adapter is used with the larger standalone pool.
  unsigned shown = 0;
  for (int i = s.passes() - 1; i >= 0 && shown < 16; --i) {
    if (!s.pass(i, pass) || pass.target.track != focus || pass.target.slot != active[focus]) continue;
    if (!first) out.add(',');
    first = false;
    out.add('[');
    out.number(pass.id);
    out.next(pass.group);
    out.next(pass.muted);
    out.add(']');
    ++shown;
  }
  out.text("],\"rows\":");
  out.number(s.rows());
  out.text(",\"limit\":");
  out.number(maxRows);
  out.text(",\"position\":");
  out.number(uint32_t(s.transport().position / step));
  out.add('}');
}

inline bool command(mini::Sequencer &s, const Line &c, Reply &out) {
  using namespace mini;
  const auto *v = c.v;
  if (c.is("stop", 0)) {
    s.stop();
    return true;
  }
  if (c.is("one", 0)) {
    s.markOne();
    return true;
  }
  if (c.is("pass", 2)) return v[0] && v[1] <= 1 && bool(s.mutePass(v[0], v[1]));
  if (v[0] < 1 || v[0] > tracks) return false;
  const int tr = int(v[0]) - 1;
  if (c.is("grid", 2) && v[1] < 8) {
    grid(s, tr, v[1], out);
    return !out.full;
  }
  if (c.is("feel", 5)) {
    if (v[1] > 2 || v[2] > 2 || v[3] > 3 || v[4] > 1) return false;
    auto m = s.mix(tr);
    m.speed = int(v[1]) - 1;
    m.direction = Direction(v[2]);
    m.echoes = v[3];
    m.solo = v[4];
    return bool(s.mix(tr, m));
  }
  if (c.is("chain", 1)) {
    constexpr int list[] = {0, 0, 1, 2};
    return bool(s.chain(tr, list, 4));
  }
  if (v[1] >= 3) return false;
  Target target{tr, int(v[1])};
  if (c.is("launch", 2))
    return bool(s.request({Op::Launch, target, s.transport().playing ? When::NextBar : When::Now}));
  // A queued scene may have landed while a command was in transit.
  if (s.head(tr).slot != target.slot) return false;
  auto p = s.pattern(target);
  if (v[2] < 1 || v[2] > 128 || p.freeFrames) return false;
  if (c.is("size", 3)) {
    p.length = step * v[2];
    return bool(s.pattern(target, p));
  }
  if (!c.is("flip", 3) && !c.is("step", 3) && !c.is("hit", 10)) return false;
  const Tick at = (v[2] - 1) * step;
  if (at >= p.length) return false;
  // Only edit paired grid notes. Recorded note pairs and missing releases stay literal.
  Row r;
  Id id = 0;
  constexpr int keys[tracks] = {36, 38, 42, 50, 38, 62, 55, 74};
  Event e{at, step * 3 / 4, Midi::note(keys[tr], 100, tr, tr + 1)};
  for (int i = s.rows() - 1; i >= 0; --i) {
    if (!s.row(i, r) || r.target.track != tr || r.target.slot != target.slot || !r.event.gate ||
        r.event.at < at || r.event.at >= at + step)
      continue;
    id = r.id;
    e = r.event;
    break;
  }
  if (c.is("flip", 3)) return id ? bool(s.erase(id)) : bool(s.add(target, e));
  if (c.is("step", 3)) {
    out.text("{\"hit\":[");
    out.number(id);
    out.next(e.midi.a);
    out.next(e.midi.b);
    out.next(uint32_t((e.gate + step / 200) / (step / 100)));
    out.next(e.chance);
    out.next(e.repeats);
    out.next(e.every);
    out.text("]}");
    return !out.full;
  }
  if (v[3] != id || v[4] > 127 || !v[5] || v[5] > 127 || !v[6] || v[6] > 102400 || v[7] > 100 ||
      !v[8] || v[8] > 8 || !v[9] || v[9] > 64)
    return false;
  e.midi.a = v[4];
  e.midi.b = v[5];
  if (v[6] != uint32_t((e.gate + step / 200) / (step / 100))) e.gate = v[6] * (step / 100);
  e.chance = v[7];
  e.repeats = v[8];
  e.every = v[9];
  return id ? bool(s.update(id, e)) : bool(s.add(target, e));
}
} // namespace detail

inline bool handle(mini::Sequencer &seq, const char *line, char *reply, unsigned capacity) {
  if (!line || std::strncmp(line, "score ", 6)) return false;
  if (!reply || !capacity) return true;
  reply[0] = 0;
  detail::Reply out{reply, capacity};
  if (capacity < 4) return true;
  detail::Line input{line + 6};
  bool ok = input.parse() && detail::command(seq, input, out);
  if (!ok || !out.used || out.full) out.result(ok && !out.full);
  return true;
}
} // namespace score
