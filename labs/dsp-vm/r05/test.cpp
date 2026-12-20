// Offline R04 playback and R05 receiver comparison. No device I/O.
#include "control.hpp"
#include "fixture.hpp"
#include "r04/project.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

using namespace sweep;
using Writes = std::vector<Write>;
void testRack(const Writes &writes, const std::vector<mini::Output> &notes);

namespace {
constexpr const char *names[] = {"Sweep", "Colour", "CC74", "Knob"};
struct Score {
  mini::CueTrack track;
  mini::Sequencer player;
  Writes writes;
  std::vector<mini::Output> notes;
  const char *run;
  unsigned order = 0;
  static inline unsigned pos = 0;

  explicit Score(const char *name) : run(name) {
    pos = 0;
    assert(mini::score::load(player, track, [](void *out, unsigned n) {
      if (pos + n > sizeof sqc)
        return false;
      std::memcpy(out, sqc + pos, n);
      pos += n;
      return true;
    }));
    assert(pos == sizeof sqc);
    player.attach({this, midi, nullptr, cue});
    player.play();
  }
  static void midi(void *ctx, const mini::Output &m) {
    auto &s = *static_cast<Score *>(ctx);
    auto [status, a, b, source] = m.midi;
    if (m.track == 0 && (m.midi.on() || m.midi.off()))
      s.notes.push_back(m);
    printf("score,%s,%u,%u,%u,midi,%u,%u,%u,%u,%u,%u,%u\n", s.run, s.order, unsigned(m.frame),
           unsigned(m.position), m.id, m.track, unsigned(m.port), status, a, b, source);
    if (m.track == 0 && (status & 240) == 176 && a == 74)
      s.writes.push_back({m.frame, s.order, b, CC74});
    ++s.order;
  }
  static void cue(void *ctx, const mini::CueOutput &c) {
    auto &s = *static_cast<Score *>(ctx);
    printf("score,%s,%u,%u,%u,cue,%u,%u,%d,%d\n", s.run, s.order, unsigned(c.frame), unsigned(c.at),
           c.id, unsigned(c.kind), c.target, c.value);
    if (c.kind == mini::CueKind::Parameter) {
      assert(c.target == sweepTarget || c.target == colourTarget);
      s.writes.push_back(
          {c.frame, s.order, int16_t(c.value), c.target == sweepTarget ? Sweep : Colour});
    }
    ++s.order;
  }
  void seek(unsigned frame, mini::Tick tick) {
    assert(player.seek(tick));
    printf("score,%s,%u,%u,%u,jump\n", run, order++, frame, unsigned(tick));
  }
};

struct Packet {
  Write change;
  Frame arrived;
};
struct Reader {
  Hold hold;
  Linear line;
  Values smoothed{};
  unsigned writes = 0;
  const char *run;
  bool peer, log;
  void write(Write w) {
    ++writes;
    hold.write(w);
    line.write(w);
    if (!log)
      return;
    auto v = hold.current;
    auto sent = w.frame - (peer ? lead : 0);
    printf("trace,%s,%c,%u,%u,%u,%u,%u,%u,%s,%d,%d,%d,%d\n", run, peer ? 'B' : 'A', unsigned(sent),
           unsigned(sent) + (peer ? travel(w) : 0), unsigned(w.frame), w.order,
           unsigned(w.frame % 48), unsigned(w.frame % 64), names[w.input], w.raw, v.colour,
           v.feedback, v.pan);
  }
  static unsigned travel(Write w) {
    // At 288000, CC74 reaches the queue before the earlier Pan point.
    return w.input == CC74 ? 13 : 31;
  }
  Values tick() {
    smoothed = line.tick();
    return hold.tick();
  }
};
struct Split {
  unsigned n;
  unsigned width(unsigned index) const { return n ? n : 47 + index % 3; }
};

struct Sample {
  Values step, linear;
};
using Timeline = std::vector<Sample>;
// Independent dense producer writes each position. The persistent interleaved
// reader sees each position immediately. The later whole-block reader sees the last.
Timeline dense(const Writes &writes, unsigned length) {
  Timeline samples(length);
  Values v = fan(0);
  Linear l;
  unsigned next = 0;
  for (unsigned f = 0; f < length; ++f) {
    while (next < writes.size() && writes[next].frame == f) {
      assert(valid(writes[next]));
      apply(v, writes[next]);
      l.write(writes[next++]);
    }
    samples[f] = {v, l.tick()};
  }
  assert(next == writes.size());
  return samples;
}
void compare(const char *run, const Writes &writes, const Timeline &ref, Split split, bool peer,
             bool faults = false) {
  std::vector<Packet> wire;
  const unsigned shift = peer ? lead : 0;
  for (Write w : writes) {
    auto sent = w.frame;
    w.frame += shift;
    if (faults && w.input == Knob)
      continue; // transmission missing
    auto delayed = faults && w.input == Colour;
    wire.push_back({w, delayed ? w.frame + 1 : sent + (peer ? Reader::travel(w) : 0)});
  }
  std::stable_sort(wire.begin(), wire.end(), [](auto a, auto b) { return a.arrived < b.arrived; });
  Inbox in;
  Reader reader{{}, {}, {}, 0, run, peer, split.n == 48};
  unsigned late = 0, next = 0, peak = 0, wrong = 0, windows = 0, changed = 0, maxEarly = 0;
  int first = -1;
  Values cell = fan(0);
  unsigned end = unsigned(ref.size()) + shift;
  for (unsigned base = 0; base < end;) {
    unsigned n = std::min(split.width(windows++), end - base);
    // Local score is produced for this interval. B only sees mail that actually
    // arrived before it starts processing the interval.
    while (next < wire.size() && wire[next].arrived <= (peer ? base : base + n - 1)) {
      auto packet = wire[next++];
      auto status = in.push(packet.change, base);
      if (faults && packet.change.input == Colour) {
        assert(status == Inbox::late);
        ++late;
        if (reader.log)
          printf("test,late,%u,%u,%u\n", unsigned(packet.change.frame), unsigned(packet.arrived),
                 base);
      } else
        assert(status == Inbox::accepted);
    }
    peak = std::max(peak, in.count);
    Values window[64];
    assert(n <= 64);
    for (unsigned i = 0; i < n; ++i) {
      unsigned f = base + i;
      window[i] = f < shift ? fan(0) : ref[f - shift].step;
    }
    // A block producer overwrites the same cells before the consumer starts.
    for (unsigned j = 0; j < in.count && in.queue[j].frame < base + n; ++j) {
      apply(cell, in.queue[j]);
      maxEarly = std::max(maxEarly, unsigned(in.queue[j].frame - base));
    }
    assert(cell == window[n - 1]);
    auto missed = render(in, reader, base, n, [&](unsigned i, Values v) {
      unsigned f = base + i;
      Values smooth = f < shift ? fan(0) : ref[f - shift].linear;
      assert(v == window[i] && reader.smoothed == smooth);
      changed += (v != smooth);
      if (cell != v) {
        ++wrong;
        if (first < 0)
          first = int(f);
      }
      if (!peer && std::string_view(run) == "straight" && f >= 287984 && f <= 288383 &&
          (split.n == 48 || split.n == 64))
        printf("zoom,%u,%u,%d,%d,%d\n", split.n, f, cell.colour, v.colour, smooth.colour);
      if (reader.log && !peer &&
          (f == 288123 || f == 288124 || f == 288239 || f == 288363 || f == knobFrame - 1 ||
           f == knobFrame || f == knobFrame + slew - 1 || f == 316799 || f == 316800 ||
           f == 403200 || f == 403439 || f == 96000 || f == 102000 || f == end - 1)) {
        printf("probe,%s,%u,%u,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", run, f, base, i, cell.colour,
               cell.feedback, cell.pan, v.colour, v.feedback, v.pan, smooth.colour, smooth.feedback,
               smooth.pan);
      }
    });
    assert(missed == 0);
    base += n;
  }
  assert(next == wire.size() && !in.count && late == unsigned(faults));
  assert(reader.writes == writes.size() - (faults ? 2u : 0u));
  printf("windows,%s,%c,%u,%u,%u,%u,%u,%u,%d,%u,%u\n", run, peer ? 'B' : 'A', split.n, end, windows,
         reader.writes, peak, wrong, first, maxEarly, changed);
}
void exercise(const char *name, const Writes &writes, unsigned length) {
  auto ref = dense(writes, length);
  for (unsigned n : {1, 24, 32, 47, 48, 49, 64, 0})
    for (bool peer : {false, true})
      compare(name, writes, ref, {n}, peer);
}

void negativeTests() {
  Inbox in;
  constexpr Frame start = (Frame(1) << 32) + 17;
  assert(in.push({start - 1, 3, 2000, Sweep}, start) == Inbox::late);
  assert(in.push({start, 3, 128, Knob}, start) == Inbox::invalid);
  assert(in.push({start, 3, -10001, Sweep}, start) == Inbox::invalid);
  for (unsigned i = 0; i < capacity; ++i)
    assert(in.push({start + 48, capacity - i, 1000, Sweep}, start) == Inbox::accepted);
  assert(in.push({start + 48, 1, 1000, Sweep}, start) == Inbox::duplicate);
  assert(in.push({start + 49, 9, 1000, Sweep}, start) == Inbox::full);
  in.drain(start, 48, [](auto, auto) { assert(false); });
  unsigned count = 0;
  in.drain(start + 48, 48, [&](unsigned i, Write w) { assert(i == 0 && w.order == ++count); });
  assert(count == capacity && in.count == 0);

  // The missing transmission leaves B at its actual value, even across a jump.
  Hold a, b;
  a.write({0, 0, 5000, Sweep});
  assert(a.current != b.current && b.current == fan(0));
  b.write({0, 0, -8000, Sweep});
  assert(in.push({199, 2, 5000, Sweep}, 200) == Inbox::late);
  render(in, b, 200, 64, [](unsigned, Values v) { assert(v == fan(-8000)); });
  assert(in.push({265, 3, -6000, Sweep}, 264) == Inbox::accepted);
  render(in, b, 264, 48, [](unsigned i, Values v) { assert(v == fan(i ? -6000 : -8000)); });

  // An omitted render interval can also leave a stale item already in the queue.
  assert(in.push({312, 4, 0, Sweep}, 312) == Inbox::accepted);
  assert(in.push({361, 5, 8000, Sweep}, 312) == Inbox::accepted);
  auto missed =
      render(in, b, 360, 48, [](unsigned i, Values v) { assert(v == fan(i ? 8000 : -6000)); });
  assert(missed == 1 && !in.count);

  // A local knob and the peer can each be the last writer. Even two writes of
  // the same numeric value are separate actions if their order differs.
  for (bool reverse : {false, true}) {
    Write knob{24, reverse ? 2u : 1u, 112, Knob}, peer{24, reverse ? 1u : 2u, 32, CC74};
    for (auto w : {peer, knob, Write{24, 0, -6000, Sweep}})
      assert(in.push(w, 0) == Inbox::accepted);
    Reader r{{}, {}, {}, 0, reverse ? "knobLast" : "peerLast", false, true};
    render(in, r, 0, 64, [&](unsigned i, Values v) {
      auto expected = i < 24 ? fan(0) : fan(7638);
      if (i >= 24 && !reverse)
        expected.colour = 1209;
      assert(v == expected);
    });
    assert(r.writes == 3);
  }
  printf("test,inbox,%u,%u,%u,%u\n", unsigned(sizeof(Values)), unsigned(sizeof(Write)),
         unsigned(sizeof(Inbox)), unsigned(sizeof(Linear)));
}
void landingTests() {
  Score s("visits");
  s.player.advance(96000);
  s.seek(96000, 3 * mini::bar + mini::beat / 4); // after Colour, before second Pan
  s.player.advance(100);
  assert(s.writes.size() == 2);
  unsigned frame = 96100;
  for (int i : {3, 1, 1}) {
    s.seek(frame, 3 * mini::bar + i * mini::beat / 2);
    s.player.advance(100);
    auto w = s.writes.back();
    assert(w.frame == frame && w.input == Sweep && w.raw == -8000 + i * 2000);
    frame += 100;
  }
  assert(s.writes.size() == 5);
  s.player.advance(slew);
  exercise("visits", s.writes, frame + slew);
}
} // namespace

int main() {
  // R04 emits the same callbacks when the host changes its clock granularity.
  for (auto width : {24, 47, 48, 49, 64}) {
    auto name = std::to_string(width);
    Score split(name.c_str());
    for (int i = 0; i < 921600; i += width)
      split.player.advance(std::min(width, 921600 - i));
  }
  negativeTests();
  landingTests();
  Score a("straight");
  a.player.advance(921600);
  assert(a.order == 49 && a.writes.size() == 13);
  exercise("straight", a.writes, 921600);
  Score b("jump");
  b.player.advance(96000);
  b.seek(96000, 128 * mini::step);
  b.player.advance(48000);
  assert(b.order == 15 && b.writes.size() == 2);
  exercise("jump", b.writes, 144000);
  auto live = a.writes;
  auto it = std::find_if(live.begin(), live.end(), [](auto w) { return w.frame > knobFrame; });
  assert(it != live.end());
  unsigned next = it->order;
  for (auto j = it; j != live.end(); ++j)
    ++j->order;
  live.insert(it, {knobFrame, next, knobRaw, Knob});
  exercise("takeover", live, 921600);
  auto lost = live;
  std::erase_if(lost, [](Write w) { return w.input == Colour || w.input == Knob; });
  auto expected = dense(lost, 921600);
  for (unsigned n : {1, 24, 32, 47, 48, 49, 64, 0})
    compare("loss", live, expected, {n}, true, true);
  testRack(live, a.notes);
}
