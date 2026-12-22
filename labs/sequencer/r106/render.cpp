// Desktop/WASM evidence adapter. Only rehearsal.hpp goes into the firmware.
#include "r101/player.hpp"
#include "rehearsal.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#ifdef NDEBUG
#error "Evidence checks must be enabled"
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#define API extern "C"
#endif

namespace {
using namespace r106;
constexpr Frame panicAt = 672096, end = stop + 24000;
enum Pass { Band, Rhythm, Reed, CutTail, ReturnTail, Panic, Synth, Reference, Manual };
constexpr Byte reference[] = {
#include "reference.inc"
};
struct Offline {};
struct Rig {
  Offline bus;
  r96::Host<Offline> host{bus};
  r101::Digital port;
  r97::Speaker<r101::Digital> sink{port};
  r101::Ingress<r101::Digital> ingress{sink};
  r101::Player<r101::Digital> player{sink};
  mmb1::Bank sd{};
  uint32_t session = 0;
  Cursor cursor;
  bool send(Gesture g) {
    return host.receive(session, {Byte(g.cable * 16 + (g.status >> 4)), g.status, g.a, g.b},
                        uint32_t(uint64_t(g.frame) * 1000000 / rate));
  }
};
Rig rig;
void reset() {
  rig.~Rig();
  new (&rig) Rig{};
  rig.player.init();
  assert(rig.player.bank);
  rig.host.observe = [](const r96::Event &e) { return rig.ingress.observe(e); };
  rig.session = rig.host.replay();
}
int16_t audio[end * 2], mono[end];
char text[65536];
size_t used;
template <class... Args> void row(const char *format, Args... args) {
  const int len = std::snprintf(text + used, sizeof text - used, format, args...);
  assert(len > 0 && size_t(len) < sizeof text - used);
  used += len;
}

// Read back the actual ordered sink blocks after Music::render. Each port
// orders its own ties. The mixer visits tracks in ascending index at each frame.
void observe(live::Music &m, Frame first) {
  int next[live::N]{};
  for (;;) {
    int t = -1;
    unsigned offset = 256;
    for (int i = 0; i < live::N; ++i) {
      auto &b = m.patch.block(m.to[i]);
      if (next[i] < b.count && b.events[next[i]].offset < offset) {
        t = i;
        offset = b.events[next[i]].offset;
      }
    }
    if (t < 0) break;
    auto e = m.patch.block(m.to[t]).events[next[t]++];
    int src = 0;
    while (src < m.sources && m.from[src] != e.origin)
      ++src;
    assert(src < m.sources);
    row("N,%u,%d,%d,%d,%d,%d\n", first + offset, t, src, e.status, e.a, e.b);
  }
}

uint32_t owners(bool down) {
  uint32_t mask = 0;
  for (auto &v : rig.player.p.m.voice)
    if (down ? v.down : v.held) mask |= 1u << v.src;
  return mask;
}
uint32_t lamps() {
  Byte data[4 * r96::lamps];
  for (unsigned i = 0; i < r96::lamps; ++i) {
    auto packet = live::panelPacket(i, rig.player.p.lamp(i));
    std::memcpy(data + 4 * i, packet.data(), 4);
  }
  return mmb1::crc32(data, sizeof data);
}
void snapshot(Frame f) {
  auto &p = rig.player.p;
  auto &m = p.m;
  unsigned active = 0, pending = 0, keys = 0, sounding = 0;
  for (int i = 0; i < live::N; ++i) {
    auto h = m.seq.head(i);
    if (h.enabled) active |= 1u << i;
    if (h.pending != mini::none) pending |= 1u << i;
  }
  for (int k : {62, 65, 69, 72})
    keys = keys * 2 + !!p.keyOwner[k];
  for (auto &v : m.voice)
    sounding += !!(v.level || v.held || v.strike);
  row("S,%u,%d,%d,%d,%u,%u,%u,%u,%u,%d,%u,%u,%d,%d,%d,%08x\n", f, m.seq.transport().playing,
      m.recording, m.panic, active, pending, owners(true), owners(false), keys,
      m.pedal[live::Music::direct + reed], sounding, m.attacks.active(), m.song.strip[reed].tone,
      p.clipLamp(0), p.clipLamp(1), lamps());
}

// Second setup path for a stock, initially stopped APC Live set. An empty
// scene cannot launch. Seed its last step, start it, stop and erase the seed.
// Discard all setup audio, including the first downbeat, in the offline sink.
void manualSetup() {
  int16_t discard[96]{};
  auto &x = rig.player;
  auto &p = x.p;
  for (Byte pad : {98, 25, 5, 98, 35, 2, 98, 27, 7, 98, 35, 2, 81, 98, 27, 7}) {
    assert(rig.send(press(p.m.frames, pad)) && rig.send(lift(p.m.frames, pad)));
    x.drain(rig.host);
    x.render(discard);
  }
  for (int i = 0; i < 1000; ++i)
    x.render(discard); // drain pre-roll note-offs
  assert(p.m.song.tempo == 120 && p.m.seq.head(reed).slot == spare && !p.m.seq.transport().playing &&
         !p.hasNotes(reed, spare));
}

void fault(Frame f) {
  // A stale pre-Panic Play is already queued. Shift+Stop invalidates it
  // before FIFO drain, including its ticket to unmute the digital sink.
  auto inject = [&](Gesture g) {
    row("X,%u,%d,%d,%d,%d\n", f, g.cable, g.status, g.a, g.b);
    return rig.send(g);
  };
  if (f == panicAt) {
    for (auto g : {press(f, 91), lift(f, 91), press(f, 98), press(f, 81)})
      assert(inject(g));
  } else if (f == panicAt + 48) {
    for (auto g : {lift(f, 81), lift(f, 98), press(f, 93), lift(f, 93), press(f, 38), lift(f, 38),
                   key(f, 62, 100)})
      assert(inject(g));
  }
}
void verifyFreshPlay() {
  auto &x = rig.player;
  assert(x.p.m.panic && !rig.sink.armed() && !r106::prepare(x.p));
  assert(rig.send(press(end, 91)) && rig.send(lift(end, 91)));
  x.drain(rig.host);
  assert(!x.p.m.panic && rig.sink.armed() && x.p.m.seq.transport().playing);
  int16_t block[96]{};
  x.render(block);
  assert(std::any_of(block, block + 96, [](auto v) { return v != 0; }));
  rig.sink.panic();
  x.service();
  assert(x.p.m.panic && !owners(false));
}
} // namespace

// Isolate the first played D4. These edge cases deliberately preserve
// stock Live monitoring, including the same-frame double attack.
API const char *gridProbe() {
  using namespace r106;
  used = 0;
  for (Frame offset : {0, 48, 2976, 3024}) {
    reset();
    auto &x = rig.player;
    auto &m = x.p.m;
    assert(prepare(x.p));
    assert(rig.cursor.dispatch(0, [](Gesture g) { return rig.send(g); }));
    int16_t scratch[96];
    for (Frame f = 0; f < 204000; f += 48) {
      if (f == offset) assert(rig.send(key(f, 62, 32)));
      if (f == offset + step) assert(rig.send(key(f, 62, 0)));
      if (f == 12000) assert(rig.send(press(f, 93)) && rig.send(lift(f, 93)));
      x.drain(rig.host);
      x.render(scratch);
      auto &b = m.patch.block(m.to[reed]);
      for (int i = 0; i < b.count; ++i) {
        auto e = b.events[i];
        if (!e.attack()) continue;
        assert(e.a == 62 && e.b == 32);
        assert(e.origin == m.from[6] || e.origin == m.from[14]);
        row("%u,%u,%d\n", offset, f + e.offset, e.origin == m.from[6] ? 6 : 14);
      }
    }
    const auto &clip = m.song.clip[reed][spare];
    assert(clip.steps[offset < 3000 ? 0 : 1].vel == 32 && !m.drops);
  }
  return text;
}

API int16_t *samples() {
  return audio;
}
API int16_t *folded() {
  return mono;
}
API const char *rehearse(int pass, unsigned width) {
  using namespace r106;
  assert(pass >= Band && pass <= Manual && (width == 48 || width == 64));
  reset();
  used = 0;
  auto &x = rig.player;
  auto &p = x.p;
  auto &m = p.m;
  if (pass == Synth) m.attacks.bind(nullptr);
  if (pass == Reference) {
    assert(mmb1::decode(reference, sizeof reference, rig.sd) == mmb1::Error::ok);
    m.attacks.bind(&rig.sd, &x.flash);
  }
  if (pass == Manual)
    manualSetup();
  else
    assert(prepare(p));
  assert(!p.hasNotes(reed, spare) && p.pattern == spare);
  if (pass == Rhythm || pass == Reed)
    for (int i = 0; i < live::N; ++i)
      m.song.strip[i].mute = pass == Rhythm ? i > 1 : i != reed;
  // The isolated rhythm, Reed and return probes need only PCM.
  const bool trace =
      pass == Band || pass == Panic || pass == Reference || pass == Synth || pass == Manual;
  for (Frame f = 0; f < end;) {
    auto index = rig.cursor.index;
    const bool interrupted = pass == Panic && f >= panicAt;
    if (interrupted) {
      fault(f);
    } else {
      assert(rig.cursor.dispatch(f, [&](Gesture g) {
        if (trace) row("G,%u,%u,%d,%d,%d,%d\n", f, rig.cursor.index, g.cable, g.status, g.a, g.b);
        return rig.send(g);
      }));
    }
    // The 64-frame diagnostic preserves the original control edges.
    // The standard 48-frame pass must not require a single split.
    Frame last = std::min(end, f + width - f % width);
    if (!interrupted) last = std::min(last, rig.cursor.nextFrame());
    if (pass == Panic) {
      if (f < panicAt)
        last = std::min(last, panicAt);
      else if (f == panicAt)
        last = std::min(last, panicAt + 48);
    }
    assert(last > f && (width != 48 || last - f == 48));
    x.drain(rig.host);
    // Tail probes close only the dry inputs. Keep accumulating the delayed
    // returns already in the Live mixer, with no reset or transport edit.
    if ((pass == CutTail && f == cut) || (pass == ReturnTail && f == back))
      for (auto &strip : m.song.strip)
        strip.mute = 1;
    auto steals = m.attacks.steals;
    m.render(audio + 2 * f, last - f);
    if (m.attacks.steals != steals) row("V,%u,%u\n", f, m.attacks.steals);
    if (!interrupted && f >= 666000 && f < 756000) {
      // The released clip A4/C5 must not cut any of the four live keys.
      unsigned held = 0;
      for (auto &v : m.voice)
        if (v.tr == reed && v.src == live::Music::direct + reed && v.held) ++held;
      assert(held == 4);
    }
    if (trace) {
      observe(m, f);
      if (f % bar == 0 || last % bar == 0 || index != rig.cursor.index || f == panicAt ||
          f == panicAt + 48 || f == 678000 || f == 714000 || f == 719040)
        snapshot(f);
    }
    if (interrupted) assert(m.panic && !owners(false) && !m.attacks.active());
    f = last;
  }
  assert(!m.seq.transport().playing && !owners(true) && !owners(false) && !m.attacks.active());
  assert(!m.recording && !m.queued && !m.drops && !m.fullSteps && !m.seq.stats().overflow);
  assert(!rig.host.count[r96::slot(r96::Origin::Replay)].drops && !rig.host.stale &&
         !rig.host.rejected && !x.conflicts);
  if (pass != Panic) assert(rig.cursor.done() && !x.rejected && !m.panic);
  for (int i = 0; i < live::Length; ++i) {
    auto cell = m.song.clip[reed][spare].steps[i];
    if (cell.vel) row("C,%d,%d,%d\n", i, cell.key, cell.vel);
  }
  for (Frame f = 0; f < end; f += 48)
    if (r97::fold48(audio + 2 * f, mono + f, 32767).limited) std::abort();
  row("T,%u,%u,%u,%u,%u,%u,%u,%u\n", rig.session, rig.cursor.index, m.attacks.hits[1],
      m.attacks.hits[2], m.attacks.steals, x.rejected, m.seq.stats().late, m.drops);
  if (pass == Panic) verifyFreshPlay();
  return text;
}

#ifndef __EMSCRIPTEN__
int main(int argc, char **argv) {
  if (argc == 2 && !std::strcmp(argv[1], "grid")) {
    std::fputs(gridProbe(), stdout);
    return 0;
  }
  if (argc != 4) return 2;
  std::fputs(rehearse(std::atoi(argv[1]), std::atoi(argv[2])), stdout);
  auto *file = std::fopen(argv[3], "wb");
  if (!file || std::fwrite(audio, sizeof audio, 1, file) != 1 ||
      std::fwrite(mono, sizeof mono, 1, file) != 1 || std::fclose(file))
    return 3;
}
#endif
