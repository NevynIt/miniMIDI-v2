// R108 digital observer. The R101 player, R96 ingress and R106 cursor are
// pinned upstream.
#include "halo.hpp"
#include "r101/player.hpp"
#include "rehearsal.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define API extern "C" EMSCRIPTEN_KEEPALIVE
#else
#include <chrono>
#define API extern "C"
#endif
#ifdef NDEBUG
#error "Run with checks enabled"
#endif

namespace {
using namespace r106;
using r96::Origin;
enum Pass { Card, Flash, Synth, Panic, Loss, Pressure, Late, Answer };
constexpr Frame end = stop + 24000, fault = 672096, boundary = 672000;
constexpr Byte bank[] = {
#include "card.inc"
};

// Little-endian, fixed-width observations. No object padding or pointers on the
// wire.
struct Block {
  uint32_t first, last, playing, rec, panic, enabled, pending, down, held, keys,
      pedal, voices, samples, tone, kitLamp, bassLamp, lamps, scheduled,
      seqVoices, liveKeys, bankId, flashHits, sdHits, steals, keySession,
      panelSession, guestSession, drops, stale, refused, blocked;
};
static_assert(sizeof(Block) == 31 * 4);
Block blocks[end / 48]{};
int16_t stereo[end * 2], mono[end];
unsigned countBlocks, used;
char logbook[131072];
template <class... Args> void row(const char *format, Args... args) {
  int n = std::snprintf(logbook + used, sizeof logbook - used, format, args...);
  assert(n > 0 && unsigned(n) < sizeof logbook - used);
  used += unsigned(n);
}

struct Bus {
  bool device() { return true; }
  bool pio() { return true; }
  unsigned painted{};
  bool write(Byte idx, const r96::Packet &packet) {
    assert(idx == 0 && packet[0] == 0x19);
    ++painted;
    return true;
  }
};
struct Fixture {
  Bus bus;
  r96::Host<Bus> host{bus};
  r101::Digital port;
  r97::Speaker<r101::Digital> sink{port};
  r101::Ingress<r101::Digital> ingress{sink};
  r101::Player<r101::Digital> player{sink};
  mmb1::Bank card{};
  r96::Lamps cache;
  r96::Packet lamps[r96::lamps]{};
  Cursor score;
  halo::Client client;
  halo::Packet proposal{}, accepted{};
  unsigned lane{}, old{}, guest{}, bankId{}, ordinal{}, outputs{}, repaint{};

  bool send(unsigned token, Gesture g) {
    bool ok = host.receive(
        token, {Byte(g.cable * 16 + (g.status >> 4)), g.status, g.a, g.b},
        uint32_t(uint64_t(g.frame) * 1000000 / rate));
    row("G,%u,%u,%u,%u,%u,%u,%u,%u\n", g.frame, ordinal++, token, g.cable,
        g.status, g.a, g.b, ok);
    return ok;
  }

  void begin(int pass) {
    // Invalid card must not shadow ROM. Invalid ROM must leave the synth
    // playable.
    if (pass == Synth)
      player.init(mmb1::embedded, sizeof mmb1::embedded - 1);
    else
      player.init();
    assert(player.bank == (pass != Synth));
    if (pass == Card || pass == Late || pass == Answer) {
      assert(mmb1::decode(bank, sizeof bank, card) == mmb1::Error::ok);
      player.p.m.attacks.bind(&card, &player.flash);
    } else {
      assert(mmb1::decode(bank, sizeof bank - 1, card) != mmb1::Error::ok);
    }
    const auto source = player.p.m.attacks.source(8);
    bankId = source == r99::Source::sd ? mmb1::crc32(bank, sizeof bank)
             : source == r99::Source::flash
                 ? mmb1::crc32(mmb1::embedded, sizeof mmb1::embedded)
                 : 0;
    assert(prepare(player.p));
    assert(host.begin(true));
    lane = pass == Loss ? host.mount(0, 0x09e8, 0x004e, 2, 2) : host.replay();
    assert(lane);
    if (pass == Pressure || pass == Late || pass == Answer) {
      guest = host.mount(1, 0, 0, 1, 0);
      assert(guest);
    }
  }

  // The R104 response is simulated in memory. Guest -> Pad is R101's factory
  // route.
  void worker(Frame f, int pass) {
    if (f == 666048) {
      halo::Note chord[4]{};
      unsigned n = 0;
      for (auto &v : player.p.m.voice)
        if (v.held && v.src == live::Music::direct + reed) {
          assert(n < 4);
          chord[n++] = {Byte(v.key), Byte(v.goal / 100), 0, 0};
        }
      assert(n == 4 && client.bind(halo::compose(client.hello(1), 17)));
      assert(client.request(1, 4, 8, boundary, chord, n));
      proposal = halo::compose(client.query, 17);
      assert(halo::playable(proposal));
    }
    if (f == boundary - (pass == Late ? 48 : 96)) {
      auto stale = proposal;
      --stale.tag.scene;
      halo::seal(stale);
      assert(client.receive(stale, f) == halo::Stale);
      auto result = client.receive(proposal, f);
      if (pass == Late) {
        assert(result == halo::Late && !client.take(accepted, f));
      } else {
        assert(result == halo::Accepted &&
               client.receive(proposal, f) == halo::Duplicate);
        assert(client.take(accepted, f) &&
               halo::matches(accepted.tag, client.query.tag));
      }
      row("W,%u,%u,%u,%u\n", f, result, proposal.count, accepted.count);
    }
    for (unsigned i = 0; i < accepted.count; ++i) {
      auto n = accepted.notes[i];
      if (f == boundary + n.step * step)
        assert(send(guest, key(f, n.key, n.velocity)));
      if (f == boundary + (n.step + n.length) * step)
        assert(send(guest, key(f, n.key, 0)));
    }
  }

  void drive(Frame f, int pass) {
    if (pass == Panic && f >= fault) {
      if (f == fault) {
        // Stall both R97 slots with actual pre-cut data in the Digital sink.
        // Shift + Stop must clamp before player.drain processes the stale Play.
        for (Frame start : {f - 96, f - 48}) {
          int16_t block[48];
          assert(r97::fold48(stereo + 2 * start, block, 32767).peak > 0);
          assert(sink.push48(block));
        }
        assert(!sink.ready() && sink.armed());
        for (auto g : {press(f, 91), lift(f, 91), press(f, 98), press(f, 81)})
          assert(send(lane, g));
        assert(!sink.armed());
      }
      if (f == fault + 48)
        for (auto g : {lift(f, 81), lift(f, 98), press(f, 93), lift(f, 93),
                       press(f, 38), lift(f, 38), key(f, 62, 100)})
          assert(send(lane, g));
      return;
    }
    assert(score.dispatch(f, [&](Gesture g) { return send(lane, g); }));
    if (pass == Late || pass == Answer)
      worker(f, pass);
    if (pass == Loss && f == fault) {
      old = lane;
      assert(send(old, key(f, 75, 120))); // pending attack on the old interface
      assert(host.detach(old));
      lane = host.mount(0, 0x09e8, 0x004e, 2, 2);
      assert(lane && lane != old);
      bus.painted = 0;
    }
    if (pass == Pressure && f == fault) {
      old = lane;
      for (int i = 0; i < 16; ++i)
        assert(send(old, key(f, 75, 100)));
      assert(
          !send(old, pedal(f, 0))); // lost release renews only the Replay token
      lane = host.session(Origin::Replay);
      assert(lane != old && send(guest, key(f, 69, 90)));
    }
    if ((pass == Loss || pass == Pressure) && f == fault + 48) {
      assert(send(lane, key(f, 69, 87))); // same pitch as the still-active clip
      assert(!send(old, key(f, 69, 0)));
    }
    if (pass == Pressure && f == fault + 192)
      assert(send(guest, key(f, 69, 0)));
  }

  // Recover the actual mixer's tie order, by sample offset, track, then port
  // FIFO.
  void deliveries(Frame f) {
    auto &m = player.p.m;
    int seen[live::N]{};
    for (;;) {
      int track = -1;
      unsigned offset = 256;
      for (int t = 0; t < live::N; ++t) {
        auto &b = m.patch.block(m.to[t]);
        if (seen[t] < b.count && b.events[seen[t]].offset < offset) {
          track = t;
          offset = b.events[seen[t]].offset;
        }
      }
      if (track < 0)
        return;
      auto e = m.patch.block(m.to[track]).events[seen[track]++];
      int s = 0;
      while (s < m.sources && m.from[s] != e.origin)
        ++s;
      assert(s < m.sources);
      row("N,%u,%u,%d,%d,%u,%u,%u\n", f + offset, outputs++, track, s, e.status,
          e.a, e.b);
    }
  }

  void observe(Frame f, Frame last, int pass) {
    auto &p = player.p;
    auto &m = p.m;
    deliveries(f);
    assert(countBlocks < end / 48);
    auto &b = blocks[countBlocks++];
    b = {f, last, m.seq.transport().playing, m.recording, m.panic};
    for (int i = 0; i < live::N; ++i) {
      auto h = m.seq.head(i);
      if (h.enabled)
        b.enabled |= 1u << i;
      if (h.pending != mini::none)
        b.pending |= 1u << i;
    }
    for (auto &v : m.voice) {
      if (v.down)
        b.down |= 1u << v.src;
      if (v.held)
        b.held |= 1u << v.src;
      b.liveKeys += v.held && v.src == live::Music::direct + reed;
      b.voices += !!(v.level || v.held || v.strike);
    }
    for (int k : {62, 65, 69, 72})
      b.keys = 2 * b.keys + !!p.keyOwner[k];
    b.pedal = m.pedal[live::Music::direct + reed];
    b.samples = m.attacks.active();
    b.tone = m.song.strip[reed].tone;
    b.kitLamp = p.clipLamp(0);
    b.bassLamp = p.clipLamp(1);
    bool changed = f == 0;
    for (unsigned i = 0; i < r96::lamps; ++i) {
      auto packet = live::panelPacket(i, p.lamp(i));
      if (!f || packet != lamps[i]) {
        lamps[i] = packet;
        changed = true;
        row("L,%u,%u,%u,%u,%u,%u\n", f, i, packet[0], packet[1], packet[2],
            packet[3]);
      }
    }
    b.lamps = changed ? mmb1::crc32(reinterpret_cast<const Byte *>(lamps),
                                    sizeof lamps)
                      : blocks[countBlocks - 2].lamps;
    if (pass == Loss) {
      cache.paint(host, Origin::Apc, [&](unsigned i) { return lamps[i]; });
      if (f >= fault && !repaint && bus.painted >= 55) {
        assert(bus.painted == 55 &&
               std::equal(cache.sent.begin(), cache.sent.end(), lamps));
        repaint = last;
        row("R,%u,%u\n", last, bus.painted);
      }
    }
    b.scheduled = m.seq.scheduled();
    b.seqVoices = m.seq.voices();
    b.bankId = bankId;
    b.flashHits = m.attacks.hits[1];
    b.sdHits = m.attacks.hits[2];
    b.steals = m.attacks.steals;
    b.keySession = player.owner[0];
    b.panelSession = player.owner[1];
    b.guestSession = player.owner[2];
    b.drops = host.count[r96::slot(Origin::Replay)].drops;
    b.stale = host.stale;
    b.refused = host.rejected;
    b.blocked = player.rejected;
    if (pass == Panic && f == fault)
      for (int i = 0; i < m.seq.scheduled(); ++i) {
        mini::Scheduled q;
        assert(m.seq.scheduled(i, q));
        row("Q,%u,%d,%u,%u,%lld\n", f, q.track, q.midi.status, q.midi.a,
            (long long)q.remaining);
      }
  }
};
Fixture rig;
} // namespace

API const Block *states() { return blocks; }
API const char *trace() { return logbook; }
API const int16_t *audio() { return stereo; }
API const int16_t *folded() { return mono; }
API unsigned traceBytes() { return used; }
API unsigned run(int pass, unsigned width) {
  assert(pass >= Card && pass <= Answer && (width == 48 || width == 64));
  rig.~Fixture();
  new (&rig) Fixture{};
  used = countBlocks = 0;
  rig.host.observe = [](const r96::Event &e) { return rig.ingress.observe(e); };
  rig.host.disconnected = [](Origin o) { rig.ingress.disconnect(o); };
  rig.begin(pass);
  auto &x = rig.player;
  auto &m = x.p.m;
#ifndef __EMSCRIPTEN__
  using Clock = std::chrono::steady_clock;
  const bool measure = std::getenv("REPLAY_TIMING") && width == 48;
  uint64_t worst = 0, total = 0;
  unsigned worstFrame = 0, overruns = 0;
#endif
  for (Frame f = 0; f < end;) {
    rig.drive(f, pass);
    Frame last = std::min(end, f + width - f % width);
    auto edge = [&](Frame t) {
      if (t > f)
        last = std::min(last, t);
    };
    if (pass != Panic || f < fault)
      edge(rig.score.nextFrame());
    if (pass == Panic || pass == Loss || pass == Pressure) {
      edge(fault);
      edge(fault + 48);
      if (pass == Pressure)
        edge(fault + 192);
    }
    if (pass == Late || pass == Answer) {
      edge(666048);
      edge(boundary - (pass == Late ? 48 : 96));
      for (unsigned i = 0; i < rig.accepted.count; ++i) {
        auto n = rig.accepted.notes[i];
        edge(boundary + step * n.step);
        edge(boundary + step * (n.step + n.length));
      }
    }
#ifndef __EMSCRIPTEN__
    const auto before = measure ? Clock::now() : Clock::time_point{};
#endif
    x.drain(rig.host);
    if (width == 48) {
      assert(last - f == 48);
      x.render(stereo + 2 * f);
    } else {
      assert(last > f && !x.showing);
      m.render(stereo + 2 * f, last - f);
    }
#ifndef __EMSCRIPTEN__
    if (measure) {
      auto ns = uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                             Clock::now() - before)
                             .count());
      total += ns;
      overruns += ns > 1000000;
      if (ns > worst) {
        worstFrame = f;
        worst = ns;
      }
    }
#endif
    rig.observe(f, last, pass);
    f = last;
  }
#ifndef __EMSCRIPTEN__
  if (measure)
    std::fprintf(stderr, "%d,%u,%llu,%llu,%u,%u\n", pass, countBlocks,
                 (unsigned long long)(total / countBlocks),
                 (unsigned long long)worst, worstFrame, overruns);
#endif
  assert(!m.drops && !m.fullSteps && !m.queued && !m.seq.stats().overflow &&
         !x.conflicts);
  assert(!m.seq.transport().playing && !m.recording && !m.attacks.active());
  unsigned limited = 0, rails = 0;
  for (Frame f = 0; f < end; f += 48)
    limited += r97::fold48(stereo + 2 * f, mono + f, 32767).limited;
  for (int16_t v : stereo)
    rails += std::abs(int(v)) >= 32767;
  row("T,%u,%u,%u,%u,%u\n", limited, rails, unsigned(m.seq.stats().late),
      m.drops, x.conflicts);
  if (pass == Panic) {
    const auto stats = rig.sink.stats();
    assert(m.panic && !rig.sink.armed() && stats.discarded == 2 &&
           !stats.signal);
    assert(rig.send(rig.lane, press(end, 91)) &&
           rig.send(rig.lane, lift(end, 91)));
    x.drain(rig.host);
    int16_t first[96]{};
    x.render(first);
    assert(rig.sink.armed() && !m.panic &&
           std::any_of(first, first + 96, [](auto v) { return v; }));
    rig.sink.panic();
    x.service();
    assert(!rig.sink.armed() && m.panic);
  }
  return countBlocks;
}
#ifndef __EMSCRIPTEN__
int main(int argc, char **argv) {
  if (argc != 3)
    return 2;
  unsigned n = run(std::atoi(argv[1]), std::atoi(argv[2]));
  unsigned sizes[]{n, used};
  return std::fwrite(sizes, sizeof sizes, 1, stdout) != 1 ||
         std::fwrite(blocks, sizeof(Block), n, stdout) != n ||
         std::fwrite(logbook, 1, used, stdout) != used ||
         std::fwrite(stereo, sizeof stereo, 1, stdout) != 1 ||
         std::fwrite(mono, sizeof mono, 1, stdout) != 1;
}
#endif
