// Host + WASM rehearsal only. No driver, wall clock, microphone or audio device.
#include "hesitation.hpp"
#include "phrase.hpp"
#include "r105/answer.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#ifdef NDEBUG
#error "Run the fixture with evidence checks enabled"
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

namespace {
using namespace r106;
using namespace r125;
using Music = live::Music;
enum Pass { Control, HeldBack, Chord, Unpatched, SoloKeys, SoloGrid, SoloAnswer, Break };
static_assert(bar == barFrames && stop == length);
int16_t audio[2 * length];
char trace[65536];
size_t used;
template <class... Args> void logRow(const char *format, Args... args) {
  const int len = std::snprintf(trace + used, sizeof trace - used, format, args...);
  assert(len > 0 && size_t(len) < sizeof trace - used);
  used += len;
}
struct Offline {};
struct Rig {
  Offline bus;
  r96::Host<Offline> host{bus};
  r101::Digital port;
  r97::Speaker<r101::Digital> sink{port};
  r101::Ingress<r101::Digital> ingress{sink};
  r101::Player<r101::Digital> player{sink};
  uint32_t session{};
  r105::Answer worker;
  void send(Gesture g) {
    logRow("G,%u,%d,%d,%d,%d\n", g.frame, g.cable, g.status, g.a, g.b);
    assert(host.receive(session, {Byte(g.cable * 16 + (g.status >> 4)), g.status, g.a, g.b},
                        g.frame / 48 * 1000));
  }
};
Rig rig;
Music &fresh() {
  rig.~Rig();
  new (&rig) Rig{};
  rig.player.init();
  rig.host.observe = [](const r96::Event &e) { return rig.ingress.observe(e); };
  rig.session = rig.host.replay();
  assert(rig.player.bank && prepare(rig.player.p));
  return rig.player.p.m;
}

// Live's factory graph has already been submitted. Expose its processed
// source blocks to a second, offline Patchbay instance, using one clock.
// The recorder only sees its own destination. Kit is a negative control.
struct Patch {
  patchbay::Engine bus;
  Memory memory;
  patchbay::Id tap{};
  unsigned offered[4]{};
  void start(unsigned mask) {
    using namespace patchbay;
    const char *names[] = {"Keys", "Reed E", "Delta", "Kit"};
    for (unsigned i = 0; i < 4; ++i)
      assert(bus.port(bus.node(), Side::source, Kind::midi, names[i]) == i);
    tap = bus.port(bus.node(), Side::sink, Kind::midi, Memory::name);
    auto &w = bus.edit();
    for (Id i = 0; i < 3; ++i)
      if (mask & (1u << i)) assert(w.set({i, tap}, true) == Error::ok);
    assert(bus.submit() == Error::ok);
    memory.begin({0, 0, 0, 120000});
  }
  void observe(const Music &m, Frame f) {
    using namespace patchbay;
    assert(bus.begin(48) == Error::ok);
    const int sources[] = {Music::direct + reed, 4 + reed, Music::delta, 4};
    for (Id i = 0; i < 4; ++i) {
      auto &b = m.patch.block(m.from[sources[i]]);
      assert(!b.dropped);
      offered[i] += b.count;
      for (unsigned j = 0; j < b.count; ++j)
        assert(bus.send(i, b.events[j]) == Error::ok);
    }
    assert(bus.run() == Error::ok && !bus.stats().dropped);
    assert(capture(memory, f, bus.block(tap), 48));
    auto now = m.seq.transport();
    assert(now.frame == f + 48 && now.position == mini::Tick(now.frame) * ticks);
    if ((f + 48) % bar == 0) memory.boundary({now.frame, now.position, now.frame / bar, now.milliBpm});
  }
  void keep() {
    Phrase phrase{};
    auto w = memory.keepEight(phrase);
    assert(w.status == mini::Recovery::Ready && !w.lost && !w.begin.frame && w.end.frame == stop);
    assert(phrase.opening.complete() && !phrase.opening.held.count && !phrase.opening.sustained.count);
    logRow("P,%u,%u,%u,%u,%u\n", offered[0], offered[1], offered[2], offered[3], unsigned(w.rows));
    for (unsigned i = 0; i < phrase.take.size(); ++i) {
      auto &r = *phrase.take.row(i);
      auto &g = r.event;
      auto m = g.message;
      logRow("M,%u,%u,%u,%d,%d,%d,%d\n", r.id, unsigned(g.frame), unsigned(g.tick), m.source, m.status,
             m.a, m.b);
    }
  }
};
Patch cables;
mini::Take<64> imported;

struct Call {
  Frame ask;
  Byte keys[4];
  enum Reply { Late, Good, Corrupt } reply;
  Byte count = 4;
};
Call calls[] = {{240000, {60, 64, 67, 71}, Call::Late},
                {336000, {62, 65, 69, 72}, Call::Good},
                {624000, {67, 70, 74, 77}, Call::Corrupt}};

// C4 through C5 on the white keys, bit 0 first. This only changes the
// keys we play into Live. The worker must derive the answer from its poll.
bool selectChord(unsigned mask) {
  constexpr Byte keys[] = {60, 62, 64, 65, 67, 69, 71, 72};
  if (!mask || mask > 255 || __builtin_popcount(mask) > 4) return false;
  auto &call = calls[1];
  call.count = 0;
  for (int i = 0; i < 8; ++i)
    if (mask & (1u << i)) call.keys[call.count++] = keys[i];
  return true;
}

// Deliver real Live key messages for half a beat either side of the poll.
// The R105 adapter reads the voice owners. No saved chord goes into compose.
void chordKeys(Frame f) {
  for (const auto &c : calls)
    if (f == c.ask - 12000 || f == c.ask + 12000)
      for (int i = 0; i < c.count; ++i)
        rig.send(key(f, c.keys[i], f < c.ask ? Byte(88 + i * 4) : Byte(0)));
}

void answer(Frame f, Music &m) {
  auto &d = rig.worker;
  d.enabled = f >= 2 * bar && f < 7 * bar;
  auto &w = d.wire;
  if (w.state == r105::Exchange::Posted) {
    auto q = w.packet;
    bool send = true, corrupt = false;
    if (q.kind == halo::Ask) {
      assert(d.asked >= 1 && d.asked <= 3);
      const auto &c = calls[d.asked - 1];
      assert(q.count == c.count && c.ask == d.posted && d.client.boundary == c.ask + bar / 2);
      // Deliver the good response one full block after the simulated key
      // releases have reached Live. No second look at the current chord.
      const unsigned arrival = c.reply == Call::Late   ? d.client.boundary - 48
                               : c.reply == Call::Good ? c.ask + 12048
                                                       : c.ask + 48;
      send = f == arrival;
      if (send) {
        corrupt = c.reply == Call::Corrupt;
        unsigned active = 0;
        for (auto &v : m.voice)
          if (v.tr == reed && v.src == Music::direct + reed && v.down) ++active;
        logRow("Q,%u,%u,%u,%d,%u,%d,%d,%d,%d\n", d.posted, f, d.client.boundary, c.reply, active,
               q.notes[0].key, q.notes[1].key, q.notes[2].key, q.notes[3].key);
      }
    }
    if (send) {
      w.packet = halo::compose(q, 52);
      if (corrupt) w.packet.notes[0].key ^= 7;
      w.state = r105::Exchange::Returned;
    }
  }
  auto before = d.ons.load();
  d.before(m);
  if (d.ons != before) {
    // All original key gates have actually ended before the answer.
    for (auto &v : m.voice)
      assert(v.src != Music::direct + reed || (!v.held && !v.down));
  }
  for (auto &c : calls) {
    const Frame due = c.ask + bar / 2;
    if (f == due) {
      const bool accepted = d.current.count != 0;
      assert(accepted == (c.reply == Call::Good));
      logRow("D,%u,%u,%u,%u\n", f, d.current.count, d.accepted.load(), d.faults.load());
    }
  }
}

void observe(const Music &m, Frame f) {
  for (int t = 0; t < live::N; ++t) {
    auto &b = m.patch.block(m.to[t]);
    for (unsigned i = 0; i < b.count; ++i) {
      auto e = b.events[i];
      int src = 0;
      while (src < m.sources && m.from[src] != e.origin)
        ++src;
      assert(src < m.sources);
      logRow("N,%u,%d,%d,%d,%d,%d\n", f + e.offset, t, src, e.status, e.a, e.b);
    }
  }
}

void finish(Music &m) {
  assert(!m.drops && !m.fullSteps && !m.patch.stats().dropped && !m.seq.stats().overflow &&
         !m.seq.stats().late && !m.recording && !m.queued && !m.panic);
  assert(!rig.player.rejected && !rig.player.conflicts && !rig.host.stale && !rig.host.rejected);
  auto &d = rig.worker;
  logRow("T,%d,%u,%u,%u,%u,%u,%u,%u\n", int(d.enabled.load()), d.asked.load(), d.accepted.load(),
         d.faults.load(), d.ons.load(), d.offs.load(), m.attacks.hits[1], m.attacks.hits[2]);
}

unsigned perform(Pass pass) {
  auto &m = fresh();
  const bool trading = pass == Break;
  mini::Take<16> duet;
  if (trading && !trade(imported, duet)) return 0;
  cables.~Patch();
  new (&cables) Patch{};
  cables.start(pass == Chord ? 4 : trading || pass == Unpatched ? 0 : 3);
  static constexpr auto control = rehearsal(false);
  static constexpr auto chord = rehearsal(true, true);
  const auto &score = pass == Control ? control : pass == Chord ? chord : hesitation;
  unsigned next = 0;
  for (Frame f = 0; f <= stop; f += 48) {
    while (next < count && score[next].frame == f)
      rig.send(score[next++]);
    if (pass == Chord) chordKeys(f);
    rig.player.drain(rig.host);
    if (pass == Chord) answer(f, m);
    if (trading) {
      if (f == cut || f == back) {
        m.launch(reed, f == cut ? -1 : spare, true);
        m.song.strip[reed].pan = f == cut ? 25 : 64;
        m.song.strip[5].pan = f == cut ? 103 : 64;
      }
      if (f >= cut && f < back)
        duet.visit(f - cut, f - cut + 48, [&](const mini::TakeRow &r) {
          auto g = r.event;
          auto x = g.message;
          int tr = x.source == Played ? reed : 5;
          assert(m.enqueue(Music::direct + tr, {Byte(g.frame + cut - f), x.status, x.a, x.b}));
          logRow("B,%u,%u,%d,%d,%d,%d\n", r.id, unsigned(cut + g.frame), tr, x.status, x.a, x.b);
        });
    }
    if (f == stop) break;
    m.render(audio + 2 * f, 48);
    observe(m, f);
    cables.observe(m, f);
  }
  assert(next == count && !m.seq.transport().playing);
  if (pass == Chord) {
    auto &d = rig.worker;
    assert(!d.enabled && d.asked == 3 && d.accepted == 1 && d.faults == 2 && d.ons == 4 && d.offs == 4);
  }
  for (unsigned i = 0; i < live::Length; ++i) {
    auto cell = m.song.clip[reed][spare].steps[i];
    if (cell.vel) logRow("C,%u,%d,%d\n", i, cell.key, cell.vel);
  }
  cables.keep();
  finish(m);
  return stop;
}

unsigned solo(Pass pass, int edit, int key) {
  Line line;
  if (!line.read(imported, pass == SoloKeys ? Played : pass == SoloGrid ? Grid : Delta)) return 0;
  auto &m = fresh();
  for (int t = 0; t < live::N; ++t)
    if (t != reed) m.launch(t, -1, true);
  const mini::Target dest{reed, spare};
  mini::Id ids[4]{};
  if (!line.place(m.seq, dest, ids)) return 0;
  assert(!line.place(m.seq, dest, ids)); // protect a populated slot
  if (edit != -1) {
    if (edit < 0 || edit >= 4 || key < 0 || key > 127) return 0;
    auto e = line.event(edit);
    e.midi.a = Byte(key);
    if (!m.seq.update(ids[edit], e)) return 0;
  }
  for (int i = 0; i < 4; ++i)
    logRow("I,%u,%u,%u\n", ids[i], line.notes[i].onId, line.notes[i].offId);
  assert(!rig.worker.enabled && !rig.worker.client.boot);
  m.seq.play();
  for (Frame f = 0; f < 2 * bar; f += 48) {
    m.render(audio + 2 * f, 48);
    observe(m, f);
  }
  m.seq.stop();
  finish(m);
  return 2 * bar;
}
} // namespace

API void clearRows() {
  imported.reset(length);
}
API int pushRow(unsigned id, unsigned f, unsigned tick, unsigned lane, unsigned status, unsigned a,
                unsigned b) {
  if (!id || f >= length || tick != f * ticks || lane > Delta || status < 128 || status > 191 ||
      a > 127 || b > 127)
    return 0;
  mini::Midi midi{Byte(status), Byte(a), Byte(b), Byte(lane)};
  return int(bool(imported.add(mini::Gesture::midi({f, tick, midi, mini::Port::Direct, 0, 0}), id)));
}
API int16_t *samples() {
  return audio;
}
API const char *rows() {
  return trace;
}
API unsigned render(int mode, int edit, int key, unsigned chord) {
  if (mode == Chord && !selectChord(chord)) return 0;
  if (mode < Control || mode > Break) return 0;
  used = 0;
  trace[0] = 0;
  Pass pass = Pass(mode);
  return pass >= SoloKeys && pass <= SoloAnswer ? solo(pass, edit, key) : perform(pass);
}

#ifndef __EMSCRIPTEN__
int main(int argc, char **argv) {
  if (argc != 5 && argc != 6) return 2;
  clearRows();
  unsigned id, f, tick, src, status, a, b;
  for (;;) {
    int fields = std::scanf("%u,%u,%u,%u,%u,%u,%u", &id, &f, &tick, &src, &status, &a, &b);
    if (fields == EOF) break;
    if (fields != 7 || !pushRow(id, f, tick, src, status, a, b)) return 4;
  }
  unsigned frames = render(std::atoi(argv[1]), std::atoi(argv[2]), std::atoi(argv[3]),
                           argc == 6 ? unsigned(std::atoi(argv[5])) : 0xaa);
  if (!frames) return 5;
  std::fputs(rows(), stdout);
  auto *file = std::fopen(argv[4], "wb");
  if (!file || std::fwrite(samples(), sizeof(int16_t) * 2, frames, file) != frames || std::fclose(file))
    return 3;
}
#endif
