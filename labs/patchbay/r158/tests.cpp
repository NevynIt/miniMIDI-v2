#include "adapters.hpp"
#include "project.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <utility>
#include <vector>
using namespace r158;
#define ok(expr) assert((expr) == Code::Ok)

struct Host {
  std::vector<std::pair<Byte, Event>> log;
  Graph graph;
  unsigned panic{}, lost{}, panel{};
  static Code admit(void *, Mask slots, Mask fx) {
    if (fx & ~bit(1))
      return Code::Deadline;
    return slots & bit(16) ? Code::Memory : Code::Ok;
  }
  Host()
      : graph({this,
               [](void *p, Byte c, const Event &e) {
                 auto &h = *static_cast<Host *>(p);
                 assert(e.status >= 0xf0 || !(e.status & 15));
                 h.log.emplace_back(c, e);
                 return true;
               },
               [](void *p, Key k, const Event &e) {
                 auto &h = *static_cast<Host *>(p);
                 assert(k == 81 && e.status == 0xb7);
                 assert(h.graph.play(1, e) == Code::Busy);
                 ++h.panel;
                 return true;
               },
               [](void *p, Key, Frame) { ++static_cast<Host *>(p)->lost; },
               [](void *p, Frame) { ++static_cast<Host *>(p)->panic; },
               [](void *, Key, Byte id, Frame, unsigned n, int32_t *x) {
                 assert(id == 1);
                 for (unsigned i = 0; i < 2 * n; ++i)
                   x[i] /= 2;
               },
               admit}) {}
};
struct Wire {
  std::vector<Event> log;
  int space = 10000;
  unsigned resets{};
  IO io() {
    return {this,
            [](void *p, const Event &e) {
              auto &w = *static_cast<Wire *>(p);
              if (!w.space)
                return false;
              --w.space;
              w.log.push_back(e);
              return true;
            },
            nullptr,
            nullptr,
            nullptr,
            [](void *p) { ++static_cast<Wire *>(p)->resets; }};
  }
};
void channels() {
  Host h;
  auto &g = h.graph;
  Wire direct, ext;
  Ticket a, b, c, d, panel, unused;
  ok(g.attach({10, Keys}, {}, a));
  ok(g.attach({20, Keys, Path::OS}, {}, b));
  ok(g.attach({30, MidiOut}, direct.io(), c));
  ok(g.attach({40, MidiOut}, ext.io(), d));
  ok(g.attach({81, Panel | MidiOut}, direct.io(), panel));
  assert(g.attach({10, Keys}, {}, unused) == Code::Conflict);
  auto p = g.patch();
  assert(p.enabled == 1 && p.count == 5);
  p.port[0].thru = at(2);
  ok(g.apply(p));
  const Frame t = uint64_t(1) << 34;
  for (Byte i = 0; i < 16; ++i) {
    assert(p.port[0].in.cables[i] == bit(1 + i));
    ok(g.receive(a, {t, Byte(0x90 + i), 60, 100}));
    ok(g.receive(a, {t, Byte(0x90 + i), 60, 0}));
    assert(direct.log.back().status == 0x90 + i);
  }
  assert(g.view(10).activity.rx == 65535 && g.view(30).activity.tx == 65535 && h.log.size() == 2);
  ok(g.receive(a, {t, 0xf8, 0, 0}));
  assert(g.view(10).activity.rxSystem && !g.view(30).activity.txSystem);
  assert(direct.log.size() == 32 && h.log.size() == 2);
  p.port[0].in.cables[15] = 0;
  p.port[0].in.cables[1] = bit(1) | bit(10);
  p.port[1].in.cables[8] = bit(1);
  p.port[0].thruSystem = at(2);
  p.port[0].in.system = bit(16);
  p.port[3].out.system = bit(16);
  p.port[3].out.channels[0] = bit(2) | bit(5);
  p.zone[9] = {60, 127, -12, 64};
  p.enabled |= bit(10);
  ok(g.apply(p));
  ok(g.receive(a, {t, 0xcf, 57, 0}));
  assert(g.view(10).activity.rx == bit(16) && h.log.size() == 2);
  ok(g.receive(a, {t, 0x91, 60, 127}));
  ok(g.receive(b, {t, 0x98, 60, 127}));
  assert(h.log.size() == 5 && h.log[3].first == 10 && h.log[3].second.a == 48 &&
         h.log[3].second.b == 64);
  assert(h.log[2].first == 1 && h.log[4].first == 1 && h.log[4].second.status == 0x90);
  assert(ext.log.size() == 4 && ext.log[0].status == 0x91 && ext.log[1].status == 0x94);
  ok(g.receive(a, {t, 0xb1, 64, 127}));
  auto v = g.revision();
  p.enabled |= bit(16);
  assert(g.apply(p) == Code::Memory);
  p.enabled &= ~bit(16);
  p.zone[9].transpose = 2;
  assert(g.apply(p) == Code::Held);
  assert(g.revision() == v && g.held() == 2 && g.patch().zone[9].transpose == -12);
  ok(g.detach(a, t + 1));
  assert(g.held() == 1 && g.stats().releases == 1 && h.log[7].second.status == 0x80);
  assert(h.log[8].second.a == 48 && h.log[9].second.a == 64 && h.log[9].second.b == 0);
  assert(g.view(10).state == Code::Absent);
  auto old = a;
  ok(g.attach({10, Keys, Path::UsbHost}, {}, a));
  assert(g.receive(old, {t + 2, 0x91, 67, 1}) == Code::Stale);
  assert(g.receive(a, {t, 0xf8, 0, 0}) == Code::Stale);
  ok(g.receive(b, {t + 2, 0x98, 60, 0}));
  assert(!g.held() && h.log.back().second.status == 0x90);
  ok(g.receive(a, {t + 2, 0xf2, 1, 2}));
  assert(h.log.back().first == 16 && ext.log.back().status == 0xf2 &&
         direct.log.back().status == 0xf2);
  assert(g.play(1, {t + 3, 0x93, 65, 123}) == Code::Invalid);
  ok(g.play(1, {t + 3, 0xc0, 7, 0}));
  ok(g.receive(panel, {t + 3, 0xb7, 16, 92}));
  assert(h.panel == 1);
  ok(g.feedback(panel, {t + 3, 0x91, 45, 2}));
  assert(direct.log.back().status == 0x91);
  ok(g.detach(panel, t + 4));
  assert(h.lost == 1);
  ok(g.receive(a, {t + 4, 0x91, 55, 90}));
  assert(h.log.back().first == 1);
  ok(g.detach(d, t + 5));
  ok(g.detach(a, t + 5));
  auto n = ext.log.size();
  ok(g.attach({40, MidiOut, Path::Din}, ext.io(), d));
  assert(ext.log.size() == n + 6 && ext.log[n].a == 64 && ext.log[n + 1].a == 120 &&
         ext.log[n + 2].a == 123);
}
void protocols() {
  Host h;
  auto &g = h.graph;
  Ticket t;
  Decoder dec;
  ok(g.attach({13, Keys, Path::Din}, {}, t));
  auto p = g.patch();
  p.port[0].in.system = bit(1);
  ok(g.apply(p));
  Frame f = 0;
  for (Byte x : {0x90, 60,   0xf8, 100, 60,   0, 0xc0, 4,    7,    0xd0, 8,    0xf1,
                 1,    0xf2, 2,    3,   0xf3, 4, 0xf6, 0xfa, 0xfb, 0xfc, 0xfe, 0xff})
    ok(dec.feed(g, t, ++f, x));
  assert(h.log.size() == 15 && h.log[0].second.status == 0xf8 && h.log[1].second.time == 4);
  assert(dec.feed(g, t, f, 0xf0) == Code::Unsupported);
  for (Byte x : {1, 0xf8, 2, 0xf7})
    ok(dec.feed(g, t, ++f, x));
  assert(h.log.size() == 16 && dec.feed(g, t, f, 1) == Code::Invalid);
  Byte buf[4]{};
  for (auto &m : std::vector<std::pair<Byte, Event>>(h.log)) {
    assert(packet(7, m.second, buf));
    assert(incoming(g, t, 6, f, buf) == Code::Invalid);
    ok(incoming(g, t, 7, ++f, buf));
    assert(h.log.back().second.status == m.second.status);
  }
  buf[0] = 0x79;
  assert(incoming(g, t, 7, f, buf) == Code::Invalid);
  assert(g.receive(t, {f, 0xc0, 6, 3}) == Code::Invalid);
  assert(g.receive(t, {f, 0x90, 133, 2}) == Code::Invalid);
}

struct AudioPort {
  int16_t l{}, r{};
  unsigned calls{};
  bool good = true;
  IO io() {
    return {this, nullptr,
            [](void *p, Frame, unsigned n, int16_t *x) {
              auto &a = *static_cast<AudioPort *>(p);
              ++a.calls;
              while (n--) {
                *x++ = a.l;
                *x++ = a.r;
              }
              return a.good;
            },
            [](void *p, Frame, unsigned n, const int16_t *x) {
              auto &a = *static_cast<AudioPort *>(p);
              ++a.calls;
              a.l = x[2 * n - 2];
              a.r = x[2 * n - 1];
              return a.good;
            }};
  }
};
void audio() {
  Graph::Audio bus;
  Host h;
  auto &g = h.graph;
  Ticket a, b, c, d, blocked;
  AudioPort x{30000, -31000}, y{20000, -30500}, left, right;
  ok(g.attach({1, Capture}, x.io(), a));
  ok(g.attach({2, Capture, Path::UsbHost}, y.io(), b));
  ok(g.attach({3, Playback}, left.io(), c));
  ok(g.attach({4, Playback, Path::OS}, right.io(), d));
  assert(g.attach({5, Playback, Path::Web, 0, 44100}, right.io(), blocked) == Code::Format);
  assert(g.view(5).state == Code::Format);
  auto p = g.patch();
  assert(p.stereo(0, 2) && p.stereo(1, 2));
  p.audio[p.routes++] = {0, 3, 1, 0, -128};
  p.port[2].effect = 1;
  ok(g.apply(p));
  p.port[2].effect = 3;
  assert(g.apply(p) == Code::Deadline);
  ok(g.render(0, 48, bus));
  assert(x.calls == 1 && left.l == 25000 && left.r == -30750 && right.l == 15500 && right.r == 0);
  p.port[2].effect = 0;
  ok(g.apply(p));
  ok(g.render(48, 1, bus));
  assert(left.l == 32767 && left.r == -32768 && g.stats().clips == 2);
  x.good = right.good = false;
  assert(g.render(49, 4, bus) == Code::IO);
  assert(left.l == y.l && right.l == 0 && bus.missedIn == 1 && bus.missedOut == 8 &&
         g.stats().xruns == 2);
  ok(g.detach(b, 53));
  right.good = x.good = true;
  ok(g.render(53, 8, bus));
  assert(left.l == x.l);
  ok(g.panic(61));
  ok(g.render(61, 1, bus));
  assert(!left.l && !right.l && !right.r);
  ok(g.resume(100));
  assert(g.render(62, 1, bus) == Code::Stale);
  ok(g.render(100, 48, bus));
  assert(left.l == x.l);
  assert(g.render(148, 49, bus) == Code::Invalid);
}
void safety() {
  Host h;
  auto &g = h.graph;
  Ticket a, b, c;
  Wire w;
  ok(g.attach({1, Keys, Path::UsbHost, 77}, {}, a));
  ok(g.attach({2, MidiOut, Path::UsbHost, 77}, w.io(), b));
  auto p = g.patch();
  p.port[0].thruSystem = at(1);
  assert(g.apply(p) == Code::Cycle);
  ok(g.detach(b, 0));
  ok(g.apply(p));
  assert(g.attach({2, MidiOut, Path::UsbHost, 77}, w.io(), b) == Code::Cycle);
  ok(g.attach({2, MidiOut, Path::Din, 78}, w.io(), b));
  p.port[1].out.channels[0] = bit(4);
  ok(g.apply(p));
  ok(g.receive(a, {0, 0x90, 60, 99}));
  w.space = 0;
  assert(g.receive(a, {1, 0x80, 60, 0}) == Code::IO);
  assert(!g.held() && g.muted() && h.panic == 1 && w.resets == 2);
  assert(g.receive(a, {2, 0x90, 60, 90}) == Code::Muted);
  for (int i = 0; i < 3; ++i) {
    w.space = 1;
    assert(g.resume(3) == (i == 2 ? Code::Ok : Code::Busy));
  }
  assert(!g.muted() && w.log.size() == 4 && w.log.back().a == 123);
  w.space = 1000;
  for (unsigned i = 0; i < holds; ++i)
    ok(g.receive(a, {4, 0x90, 60, 73}));
  assert(g.receive(a, {4, 0x90, 61, 73}) == Code::Full);
  assert(g.muted() && !g.held() && h.panic == 2);
  ok(g.resume(5));
  ok(g.receive(a, {5, 0x90, 60, 73}));
  ok(g.panic(5));
  assert(!g.held());
  assert(g.attach({3, Keys, Path::Web, 0, 48000, Code::Permission}, {}, c) == Code::Permission);
  assert(g.receive(c, {6, 0x90, 60, 40}) == Code::Permission);
  ok(g.detach(c, 6));
  ok(g.attach({3, Keys, Path::Web}, {}, c));
  Project loop;
  for (unsigned i = 0; i < 4; i++)
    loop.add(i + 1, Keys | MidiOut | Capture | Playback);
  for (unsigned i = 0; i < 4; ++i)
    loop.port[i].thru = at((i + 1) % 4);
  assert(validate(loop) == Code::Cycle);
  loop.port[3].thru = 0;
  ok(validate(loop));
  assert(loop.stereo(0, 1) && loop.stereo(1, 2) && loop.stereo(2, 0));
  assert(validate(loop) == Code::Cycle);
  loop.routes = 0;
  for (unsigned i = 0; i < 4; ++i)
    loop.port[i].thru = 0;
  loop.port[3].out.channels[0] = bit(12);
  assert(validate(loop) == Code::Cycle);
}
void saveRestore() {
  Graph g;
  Ticket mem, drive, keys;
  Byte file[maxBytes]{}, bytes[maxBytes]{};
  auto ram = [](void *p, bool wr, uint32_t offset, Byte *x, unsigned n) {
    if (offset > maxBytes || n > maxBytes - offset)
      return false;
    auto y = static_cast<Byte *>(p) + offset;
    if (wr)
      std::memcpy(y, x, n);
    else
      std::memcpy(x, y, n);
    return true;
  };
  auto disk = [](void *p, bool wr, uint32_t offset, Byte *x, unsigned n) {
    auto f = static_cast<std::FILE *>(p);
    return !std::fseek(f, offset, SEEK_SET) &&
           (wr ? std::fwrite(x, 1, n, f) : std::fread(x, 1, n, f)) == n;
  };
  auto f = std::tmpfile();
  assert(f);
  ok(g.attach({1, Read | Write}, {file, nullptr, nullptr, nullptr, ram}, mem));
  ok(g.attach({2, Read | Write, Path::File}, {f, nullptr, nullptr, nullptr, disk}, drive));
  ok(g.attach({3, Keys}, {}, keys));
  auto p = g.patch();
  p.store[0] = 0;
  p.store[1] = 1;
  p.zone[2].transpose = -24;
  p.port[2].in.cables[9] = bit(3);
  auto i = p.add(4, Capture), j = p.add(5, Playback);
  assert(p.stereo(i, j, -128));
  for (unsigned k = 6; k <= ports; ++k)
    p.add(k, Keys);
  while (p.stereo(i, j)) {
  }
  ok(g.apply(p));
  ok(g.receive(keys, {42, 0x99, 60, 127}));
  auto n = save(g.patch(), bytes, sizeof bytes);
  assert(n == maxBytes && !save(p, bytes, n - 1));
  ok(g.access(g.storage(0), true, 0, bytes, n));
  ok(g.access(g.storage(1), true, 0, bytes, n));
  std::memset(bytes, 0, n);
  ok(g.detach(drive, 43));
  assert(g.access(drive, false, 0, bytes, n) == Code::Stale);
  auto old = drive;
  ok(g.attach({2, Read | Write, Path::OS}, {f, nullptr, nullptr, nullptr, disk}, drive));
  assert(g.access(old, false, 0, bytes, n) == Code::Stale);
  ok(g.access(g.storage(1), false, 0, bytes, n));
  assert(!std::memcmp(file, bytes, n));
  Project q;
  for (unsigned k = 0; k < n; ++k) {
    assert(load(bytes, k, q) != Code::Ok);
    bytes[k] ^= 1;
    assert(load(bytes, n, q) != Code::Ok);
    bytes[k] ^= 1;
  }
  ok(load(bytes, n, q));
  assert(q.zone[2].transpose == -24 && q.audio[0].gain == -128 && !q.port[2].in.active);
  Host h;
  auto &again = h.graph;
  ok(again.apply(q));
  assert(again.view(3).state == Code::Absent);
  ok(again.attach({3, Keys, Path::UsbHost}, {}, keys));
  assert(again.patch().port[2].in.cables[9] == bit(3));
  assert(save(again.patch(), bytes, n) == n && !std::memcmp(file, bytes, n));
  assert(again.attach({42, Read}, {}, mem) == Code::Full);
  ok(g.detach(drive, 44));
  std::fclose(f);
}
int main() {
  channels();
  protocols();
  audio();
  safety();
  saveRestore();
  std::printf("PASS channel maps, raw Thru, System, panels, held merge, lease turnover, busy "
              "recovery, audio, budget, cycles, project, RAM + file\n");
  std::printf("host bytes Graph=%zu Audio=%zu Project=%zu PB01<=%u\n", sizeof(Graph),
              sizeof(Graph::Audio), sizeof(Project), maxBytes);
}
