#include "player.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace r101;
using namespace r96;
struct Bus {
  int starts = 0, polls = 0, writes = 0;
  bool device() { return true; }
  bool pio() {
    ++starts;
    return true;
  }
  void serviceDevice() { ++polls; }
  void serviceHost() {}
  bool write(unsigned, Packet p) {
    assert(p[0] == 0x19);
    ++writes;
    return true;
  }
  void flush(unsigned) {}
};
struct Rig {
  Bus bus;
  Host<Bus> host{bus};
  Digital io;
  r97::Speaker<Digital> sink{io};
  Ingress<Digital> ingress{sink};
  Player<Digital> player{sink};
  int16_t pcm[96]{};
  bool sound() {
    for (auto v : pcm)
      if (v)
        return true;
    return false;
  }
  void run() {
    player.drain(host);
    player.render(pcm);
  }
  bool midi(uint32_t id, unsigned cable, unsigned status, Byte n, Byte v = 0) {
    return host.receive(
        id, {Byte((cable << 4) | (status >> 4)), Byte(status), n, v}, 0);
  }
  void tap(uint32_t id, Byte n) {
    assert(midi(id, 1, 144, n, 127));
    assert(midi(id, 1, 128, n));
  }
};
static Rig travel, wired, fallback;
static Rig *active;
void init(Rig &r, bool enable, bool corrupt = false) {
  active = &r;
  r.host.observe = [](const Event &e) { return active->ingress.observe(e); };
  r.host.disconnected = [](Origin o) { active->ingress.disconnect(o); };
  assert(r.host.begin(enable));
  r.host.poll();
  assert(r.bus.starts == enable && r.bus.polls == 1);
  if (corrupt)
    r.player.init(mmb1::embedded, 42);
  else
    r.player.init();
  auto &m = r.player.p.m;
  assert(r.player.bank == !corrupt && !m.panic && !m.seq.transport().playing);
  assert(m.song.master == 83 && m.song.tempo == 112 && m.song.kit == 0);
  assert(m.song.midi.wet[0] == 4 && m.song.audio.wet[0] == 255);
  assert(m.attacks.source(9) == r99::Source::synth);
  for (int i = 0; i < 128; ++i) {
    r.run();
    assert(!r.sound() && !r.sink.armed());
  }
}
void concert() {
  Rig &r = travel;
  init(r, false);
  assert(!r.host.mount(1, 0x09e8, 0x004e, 2, 2));
  auto &x = r.player;
  auto &m = x.p.m;
  assert(x.start(0));
  std::vector<int16_t> audio;
  std::vector<int16_t> folded(endFrame);
  unsigned peak = 0, rails = 0, monoPeak = 0;
  for (unsigned f = 0; f < endFrame; f += 48) {
    r.run();
    audio.insert(audio.end(), r.pcm, r.pcm + 96);
    auto fold = r97::fold48(r.pcm, folded.data() + f, 32767);
    monoPeak = std::max(monoPeak, fold.peak);
    assert(!fold.limited);
    for (int v : r.pcm) {
      peak = std::max(peak, unsigned(std::abs(v)));
      rails += std::abs(v) == 32767;
    }
    if (f >= 384000 && f < 576000) {
      assert(!m.seq.head(0).enabled && !m.seq.head(1).enabled);
    } else
      assert(m.seq.head(0).enabled && m.seq.head(1).enabled);
    if ((f + 48) % 96000 == 0) {
      auto data =
          reinterpret_cast<const Byte *>(audio.data() + audio.size() - 192000);
      printf("bar=%u stereo=%08x hits=%u\n", (f + 48) / 96000,
             mmb1::crc32(data, 384000), m.attacks.hits[1]);
    }
  }
  r.run();
  assert(!r.sound() && !x.showing && x.completed == 1 && x.cursor == endFrame);
  assert(!m.attacks.active() && !m.drops && !m.seq.transport().playing &&
         !rails);
  assert(!r.host.online(Origin::Pc) && m.attacks.hits[1] > 4 &&
         !m.attacks.hits[2]);
  printf("show=%u stereo=%08x peak=%u rails=%u flash=%u drops=%u stopped=1\n",
         x.cursor,
         mmb1::crc32(reinterpret_cast<const Byte *>(audio.data()),
                     audio.size() * 2),
         peak, rails, m.attacks.hits[1], m.drops);
  printf("mono=%08x monitorPeak=%u\n",
         mmb1::crc32(reinterpret_cast<const Byte *>(folded.data()),
                     folded.size() * 2),
         monoPeak);
  auto pc = r.host.pc();
  assert(r.midi(pc, 2, 144, 62, 100));
  r.run();
  assert(r.sound() && m.attacks.active());
  assert(r.midi(pc, 1, 176, 55, 1));
  assert(r.midi(pc, 2, 176, 64, 127));
  assert(r.midi(pc, 2, 128, 62));
  r.run();
  assert(m.song.master == 86 && m.pedal[0]);
  assert(r.host.detach(pc));
  r.run();
  assert(!m.attacks.active() && !m.pedal[0]);
  for (auto &v : m.voice)
    assert(!v.held && !v.down);
  puts("R95 gate, stopped factory, no-host show, native Keys + pedal + K8 + "
       "detach OK");
}
void ports() {
  Rig &r = wired;
  init(r, true);
  auto &x = r.player;
  auto &m = x.p.m;
  auto apc = r.host.mount(0, 0x09e8, 0x004e, 2, 2);
  auto sim = r.host.mount(1, 0xf00d, 0x0096, 2, 2);
  assert(apc && sim && apc != sim);
  r.tap(apc, 98);
  r.tap(apc, 27);
  r.tap(apc, 34);
  assert(r.midi(apc, 0, 144, 62, 99));
  r.run();
  for (int n : {24, 29})
    assert(x.p.lamp(live::coord(n)) == 0x960d);
  for (int n : {16, 6})
    assert(x.p.lamp(live::coord(n)) == 0x990d);
  Lamps lamps;
  auto repaint = [&](Origin o) {
    for (int i = 0; i < 7; ++i)
      lamps.paint(r.host, o, [&](unsigned i) {
        return live::panelPacket(i, x.p.lamp(i));
      });
  };
  repaint(Origin::Apc);
  assert(r.bus.writes == 55);
  r.tap(apc, 91);
  r.run();
  assert(m.seq.transport().playing);
  auto held = [&](int source) {
    for (auto &v : m.voice)
      if (v.key == 62 && v.src == source && v.held)
        return true;
    return false;
  };
  assert(held(14) && held(6));
  assert(r.midi(apc, 0, 144, 70, 100));
  assert(r.host.detach(apc));
  auto fresh = r.host.mount(0, 0x09e8, 0x004e, 2, 2);
  assert(fresh && fresh != apc);
  r.run();
  assert(!held(14) && held(6) && r.host.stale == 1);
  repaint(Origin::Apc);
  repaint(Origin::Sim);
  assert(r.bus.writes == 165);
  assert(r.midi(fresh, 1, 144, 98, 127));
  for (int i = 0; i < 31; ++i)
    assert(r.midi(fresh, 0, 144, 64, 100));
  assert(!r.midi(fresh, 1, 144, 81,
                 127)); // dropped by full lane, clamp already fired
  assert(r.sink.stamp().epoch == 1 && !r.sink.armed());
  r.run();
  assert(!r.sound() && m.panic && !m.attacks.active() &&
         !m.seq.transport().playing);
  assert(!x.start(0) && !x.start(1));
  fresh = r.host.session(Origin::Apc);
  r.tap(fresh, 93);
  r.tap(fresh, 91);
  r.run();
  assert(!r.sound() && m.panic);
  assert(r.midi(fresh, 1, 128, 81) && r.midi(fresh, 1, 128, 98));
  r.tap(fresh, 91);
  r.run();
  assert(!m.panic && r.sound() && m.seq.transport().playing);
  r.sink.panic();
  r.run();
  assert(!r.sound() && !m.attacks.active() && m.panic);
  printf("modelled mk2 and Sim lamps=%d stale=%u injected full-lane drops=%u "
         "panic=2 fresh Play OK\n",
         r.bus.writes, r.host.stale.load(), r.host.count[0].drops);
}
// A local rehearsal must not borrow a previous keyboard session. Remove
// that keyboard with the local chord held and its sustain pedal down.
void independentScore() {
  static Rig r;
  init(r, false);
  auto pc = r.host.pc();
  assert(r.midi(pc, 2, 144, 72, 80));
  r.run();
  assert(r.midi(pc, 2, 128, 72));
  assert(r.midi(pc, 1, 144, 98, 127));
  r.tap(pc, 93);
  assert(r.midi(pc, 1, 128, 98));
  r.run();
  assert(r.player.showing);
  for (int i = 0; i < 2001; ++i)
    r.run();
  auto &m = r.player.p.m;
  assert(m.pedal[14]);
  assert(r.host.detach(pc));
  r.run();
  assert(m.pedal[14] && r.player.showing);
  unsigned chord = 0;
  for (auto &v : m.voice)
    if (v.src == 14 && v.down)
      ++chord;
  assert(chord == 3);
  auto session = r.host.replay();
  assert(r.midi(session, 1, 176, 55, 127));
  r.run();
  assert(m.song.master == 80);
  r.tap(session, 81);
  r.run();
  assert(!r.player.showing && !r.sound() && !m.pedal[14]);
  puts("Shift + Record, detach through scripted chord, replay K8, early Stop "
       "OK");
}

struct Stalled : Digital {
  bool busy = true;
  int clamps = 0, primes = 0;
  bool idle() { return !busy; }
  void clamp() { ++clamps; }
  void prime(const uint32_t *zero) {
    for (unsigned i = 0; i < 48; ++i)
      assert(!zero[i]);
    ++primes;
  }
};
void stall() {
  static Stalled io;
  static r97::Speaker<Stalled> sink(io);
  static Player<Stalled> player(sink);
  player.init();
  assert(sink.arm({0, true}));
  int16_t mono[48] = {512};
  assert(sink.push48(mono) && sink.push48(mono) && !sink.ready());
  sink.panic();
  assert(io.clamps && player.service() && player.p.m.panic);
  for (unsigned i = 0; i < 1000; ++i)
    assert(!player.service() && !sink.arm({1, true}));
  io.busy = false;
  player.service();
  assert(!sink.arm({0, true}) && sink.arm({1, true}));
  assert(io.primes == 2 && sink.stats().discarded == 2);
  puts("DMA stall model, both banks purged, 1000 busy polls, zero prime, stale "
       "rearm rejected");
}

int main() {
  concert();
  stall();
  independentScore();
  ports();
  Rig &r = fallback;
  init(r, false, true);
  auto pc = r.host.pc();
  r.midi(pc, 2, 144, 62, 100);
  r.run();
  assert(r.sound() && !r.player.p.m.attacks.active());
  puts("bad flash bank -> synth OK");
}
