// Standalone offline rehearsal. R79 descriptors and real R64 Soft Keys.
// All signals end in private digital memory. No platform I/O.
#include "r79/fixtures.hpp"
#include "starter.hpp"
#include "usb.hpp"
#include <cassert>
#include <cstdio>
using namespace r158;
using usb::inv::Hub;
using usb::inv::Result;
static uint32_t mount(Hub &hub, unsigned device, Byte address) {
  auto &f = replay::fixtures[device];
  uint32_t id = 0;
  assert(hub.attach(replay::sockets[device], address, f.vid, f.pid, f.config, f.clock, id) ==
         Result::Ok);
  return id;
}
static void inventory() {
  Hub hub{};
  for (unsigned i = 0; i < 6; ++i) {
    auto id = mount(hub, i, i + 1);
    auto n = hub.find(id);
    unsigned total = 0;
    for (unsigned j = 0; j < n->count; ++j) {
      auto info = usb::describe(hub, id, j, j + 1, i + 1, 48000);
      assert(info.caps);
      total += info.blocked == Code::Ok;
    }
    std::printf("%s %s offered=%u eligible=%u\n", replay::fixtures[i].source,
                replay::fixtures[i].name, n->count, total);
    if (i == 0) {
      Graph g;
      usb::Binding blocked;
      assert(blocked.open(g, hub, id, 0, 66, 2, {}) == Code::Unsupported);
      assert(!blocked.lease && g.view(66).state == Code::Unsupported);
      assert(blocked.close(g, hub, 0) == Code::Ok);
    }
    if (i == 2) {
      auto panel = usb::describe(hub, id, 2, 1, 1, 48000);
      assert(panel.caps == (Panel | MidiOut));
    }
    if (i == 5) {
      Graph g;
      usb::Binding ports[8];
      unsigned sent = 0;
      IO io{&sent, [](void *p, const Event &e) {
              assert(e.status == 0x99 || e.status == 0x89);
              ++*static_cast<unsigned *>(p);
              return true;
            }};
      for (unsigned k = 0; k < 8; ++k)
        assert(ports[k].open(g, hub, id, k, 100 + k, 1 + k % 4, io) == Code::Ok);
      Project p = g.patch();
      for (unsigned k = 0; k < 3; ++k)
        p.port[k].thru = at(4 + k + 1);
      assert(g.apply(p) == Code::Ok);
      for (unsigned k = 0; k < 4; ++k) {
        Byte msg[4] = {Byte((k << 4) | 9), 0x99, 36, 105};
        assert(ports[k].complete(g, hub, ports[k].lease, 42, msg) == Code::Ok);
        assert(g.view(100 + k).activity.rx == bit(10));
      }
      assert(sent == 3 && hub.usage().pipes == 2);
      for (auto &b : ports)
        assert(b.close(g, hub, 43) == Code::Ok);
      assert(sent == 6 && !hub.used);
    }
  }
}
// Desktop test oracle only. Compare every frame and every ordered event.
static int16_t pcmRef[48000 * 2];
static Event eventRef[10];
struct Take {
  bool compare{};
  starter::Keys<starter::Shared> keys{};
  uint32_t hash = 2166136261u, events = 2166136261u, peak{}, last{}, count{}, sent{};
  int32_t prev[2]{};
  void mix(uint32_t &h, uint32_t x) { h = (h ^ x) * 16777619u; }
  static bool music(void *p, Byte c, const Event &e) {
    auto &a = *static_cast<Take *>(p);
    assert(c == 1);
    assert(a.count < 10);
    auto &ref = eventRef[a.count];
    if (a.compare)
      assert(ref.time == e.time && ref.status == e.status && ref.a == e.a && ref.b == e.b);
    else
      ref = e;
    ++a.count;
    for (auto x : {uint32_t(e.time), uint32_t(e.status), uint32_t(e.a), uint32_t(e.b)})
      a.mix(a.events, x);
    using E = dsp::Event;
    int kind = e.status == 0x90 ? E::On : e.status == 0x80 ? E::Off : E::CC;
    a.keys.apply({0, kind, 1, 1, e.a, e.b}); // one neutral cable, constant rack lane
    return true;
  }
  static bool capture(void *p, Frame, unsigned n, int16_t *samples) {
    auto &a = *static_cast<Take *>(p);
    int pcm[frames]{};
    a.keys.render({pcm, n}, {});
    for (unsigned i = 0; i < n; ++i)
      samples[2 * i] = samples[2 * i + 1] = int16_t(std::clamp(pcm[i], -32768, 32767));
    return true;
  }
  static void filter(void *p, Key, Byte, Frame, unsigned n, int32_t *x) {
    auto &a = *static_cast<Take *>(p);
    for (unsigned i = 0; i < 2 * n; ++i)
      x[i] = a.prev[i % 2] = (a.prev[i % 2] + x[i]) / 2;
  }
  static bool output(void *p, Frame f, unsigned n, const int16_t *x) {
    auto &a = *static_cast<Take *>(p);
    for (unsigned i = 0; i < 2 * n; ++i) {
      auto &ref = pcmRef[f * 2 + i];
      if (a.compare)
        assert(ref == x[i]);
      else
        ref = x[i];
      a.mix(a.hash, uint16_t(x[i]));
      a.peak = std::max(a.peak, unsigned(std::abs(int(x[i]))));
      if (x[i])
        a.last = uint32_t(f + i / 2);
    }
    return true;
  }
  static bool send(void *p, const Event &e) {
    Byte data[4];
    assert(packet(0, e, data));
    assert((data[1] & 15) == 4);
    ++static_cast<Take *>(p)->sent;
    return true;
  }
};
static Take run(bool driver, bool wet) {
  Hub hub{};
  usb::Binding in, out;
  Take a{};
  a.compare = driver;
  Graph g({&a, Take::music, nullptr, nullptr, nullptr, Take::filter, [](void *, Mask s, Mask fx) {
             return (s == 1 && fx <= 1) ? Code::Ok : Code::Unsupported;
           }});
  Ticket keyboard, source, sink, other;
  uint32_t id = 0;
  if (driver) {
    id = mount(hub, 2, 1); // captured APC Key 25 cable 0
    assert(in.open(g, hub, id, 0, 11, 101, {}) == Code::Ok);
    auto dongle = mount(hub, 4, 2);
    assert(out.open(g, hub, dongle, 1, 12, 102, {&a, Take::send}) == Code::Ok);
  } else {
    assert(g.attach({11, Keys}, {}, keyboard) == Code::Ok);
    assert(g.attach({12, MidiOut}, {&a, Take::send}, other) == Code::Ok);
  }
  assert(g.attach({20, Capture, Path::Board}, {&a, nullptr, Take::capture}, source) == Code::Ok);
  assert(g.attach({21, Playback}, {&a, nullptr, nullptr, Take::output}, sink) == Code::Ok);
  Project p = g.patch();
  p.port[0].in.cables[2] = bit(1);
  p.port[1].out.channels[0] = bit(5);
  assert(p.stereo(2, 3));
  p.port[3].effect = wet;
  assert(g.apply(p) == Code::Ok);
  Graph::Audio bus;
  auto msg = [&](Frame f, Byte s, Byte x, Byte y) {
    Event e{f, s, x, y};
    Byte data[4];
    assert(packet(0, e, data));
    auto r = driver ? in.complete(g, hub, in.lease, f, data) : g.receive(keyboard, e);
    assert(r == Code::Ok);
  };
  for (Frame f = 0; f < 48000; f += 48) {
    switch (f) {
    case 0:
      msg(f, 0x92, 60, 106);
      break;
    case 2400:
      msg(f, 0x92, 64, 96);
      break;
    case 4800:
      msg(f, 0x92, 67, 84);
      break;
    case 7200:
      msg(f, 0xb2, 64, 127);
      break;
    case 9600:
      msg(f, 0x92, 64, 0);
      break;
    case 14400:
      if (driver) {
        uint32_t old = in.lease;
        assert(in.close(g, hub, f) == Code::Ok && hub.detach(id) == Result::Ok);
        id = mount(hub, 2, 9);
        assert(in.open(g, hub, id, 0, 11, 101, {}) == Code::Ok);
        Byte late[4] = {9, 0x92, 64, 96};
        assert(in.complete(g, hub, old, f, late) == Code::Stale);
      } else {
        assert(g.detach(keyboard, f) == Code::Ok);
        assert(g.attach({11, Keys}, {}, keyboard) == Code::Ok);
      }
      assert(!g.held() && g.stats().releases == 2);
      break;
    case 26400:
      msg(f, 0x92, 72, 80);
      break;
    case 31200:
      msg(f, 0x82, 72, 61);
      break;
    }
    assert(g.render(f, 48, bus) == Code::Ok);
  }
  assert(!g.held() && !g.stats().clips && a.count == 10 && a.sent == 10 && a.peak > 50 &&
         a.last < 42000 && a.last > 31200);
  if (driver) {
    assert(in.close(g, hub, 48000) == Code::Ok && out.close(g, hub, 48000) == Code::Ok);
    assert(!hub.used);
  }
  std::printf("%s %s events=%u trace=%08x stereo=%08x peak=%u last=%u quiet=%u\n",
              driver ? "USB-replay" : "virtual", wet ? "filtered" : "dry", a.count, a.events, a.hash,
              a.peak, a.last, 47999 - a.last);
  return a;
}
int main() {
  inventory();
  auto a = run(false, false), b = run(true, false), c = run(false, true), d = run(true, true);
  assert(a.events == b.events && c.events == d.events && a.events == c.events);
  assert(a.hash == b.hash && c.hash == d.hash && a.hash != c.hash);
}
