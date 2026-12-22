#include "p85.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include <random>
#include <chrono>
using namespace p85;

struct Log {
  std::vector<Event> events;
  int blocked = -1;
  static bool admit(void *ctx, const Scene &s) {
    auto &log = *static_cast<Log *>(ctx);
    for (auto &a : s.parts)
      if (a.output == 0 && a.program == log.blocked)
        return false;
    return true;
  }
  static void sink(void *ctx, const Event &e) {
    auto &events = static_cast<Log *>(ctx)->events;
    if (!events.empty())
      assert(e.frame >= events.back().frame);
    if (e.kind == Kind::External) {
      assert(e.target >= 2 && e.target < 16 && e.data1 < 128 && e.data2 < 128);
      assert(e.length() == ((e.status & 240) == 192 ? 2 : 3));
    }
    if (e.kind == Kind::Local || e.kind == Kind::Drum) {
      assert(e.status == 144 || e.status == 128);
      assert(e.target < 8 && e.data1 <= 127 && e.data2 <= 127);
      if (e.kind == Kind::Drum)
        assert(e.data1 >= 27 && e.data1 <= 87);
    }
    events.push_back(e);
  }
  const Event &last() const { return events.back(); }
};

static void profiles() {
  Log log;
  Surface w(48000, Log::sink, &log, Log::admit);
  Profile p;
  p.device = usb(123, 456, 7);
  p.scene.parts[0].scale = 6;
  p.scene.parts[1].transpose = -12;
  p.scene.parts[1].output = 4;
  p.scene.parts[1].channel = 15;
  p.scene.parts[1].bank = 16383;
  p.saved = 1 << 23;
  p.presets[23].parts[0].program = 3;
  p.arps[1][2].put(-15, 7, 111);
  assert(w.attach(0, p.device, p));
  assert(w.input(0, 147, 60, 101));
  assert(log.last().status == 159 && log.last().data1 == 48);
  assert(w.sustain(1, true));
  assert(!w.attach(2, usb(123, 456, 8), p) && w.error() == Error::WrongDevice);
  assert(w.sounding() == 1 && w.state().sustain);
  auto bad = p;
  bad.scene.split = 0;
  assert(!w.attach(2, bad) && w.error() == Error::InvalidProfile);
  assert(w.sounding() == 1);
  bad = p;
  bad.sustain = 67;
  assert(!w.attach(2, bad));
  bad = p;
  bad.pulse.count = 0;
  assert(!w.attach(2, bad));
  bad = p;
  bad.pulse.meters[0] = 5;
  assert(!w.attach(2, bad));
  bad = p;
  bad.loops[3].count = 65;
  assert(!w.attach(2, bad));
  log.blocked = 3;
  assert(w.latch(2, true));
  assert(!w.input(2, 144, 47, 100) && w.error() == Error::SceneDenied);
  assert(w.input(2, 128, 47, 0));
  assert(!w.apply(3, p.presets[23]) && w.error() == Error::SceneDenied);
  assert(w.sounding() == 1 && w.profile().scene.parts[0].program == 1);
  log.blocked = -1;
  assert(w.apply(3, p.presets[23]));
  assert(w.profile().scene.parts[0].program == 3);
  assert(w.input(4, 131, 60, 0));
  assert(log.last().status == 143 && log.last().data1 == 48);
  assert(w.detach(5));
  assert(log.last().status == 191 && log.last().data1 == 64 && log.last().data2 == 0);
  assert(!w.input(6, 144, 60, 80) && w.error() == Error::Inactive);
  assert(!w.attach(4, p) && w.error() == Error::TimeReversed);
  assert(w.attach(8, p));
  assert(w.input(9, 144, 60, 100));
  Profile small;
  small.device = 17;
  small.count = 25;
  small.first = 48;
  small.pedals = 0;
  assert(w.attach(10, 17, small));
  assert(log.last().status == 143 && w.sounding() == 0);
  assert(w.key(60).held == false && !w.state().commands());

  Byte dst[maxBytes], again[maxBytes];
  size_t n = save(p, dst, maxBytes);
  assert(n && !save(p, dst, n - 1));
  assert(save(p, dst, maxBytes) == n);
  for (unsigned i = 0; i < n; ++i)
    assert(!load(bad, dst, i));
  assert(!load(bad, dst, n + 1));
  dst[3] = 0;
  assert(!load(bad, dst, n));
  dst[3] = 1;
  assert(load(bad, dst, n) && w.attach(11, p.device, bad));
  assert(w.profile().arps[1][2].hits[0].key == -15);
  assert(w.profile().scene.parts[1].transpose == -12);
  assert(save(w.profile(), again, maxBytes) == n && !std::memcmp(dst, again, n));
  for (auto &a : p.arps)
    for (auto &pat : a)
      for (unsigned i = 0; i < 64; i++)
        pat.put(i, 2, 91);
  for (auto &pat : p.loops)
    for (unsigned i = 0; i < 64; i++)
      pat.put(27 + i % 61, i / 61, 89);
  p.saved = 0xffffff;
  assert(save(p, dst, sizeof dst) == maxBytes);
  assert(load(bad, dst, sizeof dst));
  assert(save(bad, again, maxBytes) == maxBytes && !std::memcmp(again, dst, maxBytes));
  std::printf("Profile roundtrip, refusal, alternate surface, disconnect and reload passed. "
              "Profile %zu B, wire %zu B max\n",
              sizeof(Profile), maxBytes);
}

static void capacity() {
  Log log;
  Surface w(48000, Log::sink, &log);
  for (unsigned i = 0; i < Surface::maxContacts; ++i)
    assert(w.input(i, 144 + (i / 88), 21 + i % 88, 90));
  assert(!w.input(100, 146, 60, 90) && w.error() == Error::ContactsFull);
  assert(w.sounding() == 88);
  assert(w.input(101, 128, 21, 0));
  assert(w.input(102, 146, 60, 90));
  assert(w.reset(110) && !w.sounding());
  assert(!w.input(110, 144, 255, 255) && !w.sounding());

  auto old = w.profile().loops[0];
  assert(w.control(200, {Action::Beat, 0}, true));
  assert(w.advance(21800));
  assert(w.state().recording.action == Action::Beat);
  for (int i = 0; i < 65; i++) {
    int t = 21800 + 6000 * (i / 61), n = 27 + (i % 61);
    const bool ok = w.input(t, 144, n, 99);
    assert(i == 64 ? (!ok && w.error() == Error::PatternFull) : ok);
    assert(w.input(t, 128, n, 0));
  }
  assert(w.control(28000, {Action::Beat, 0}, false));
  assert(!w.state().loops && !std::memcmp(&w.profile().loops[0], &old, sizeof old));
  assert(w.control(30000, {Action::Beat, 0}, true));
  assert(w.advance(51600));
  assert(w.input(51600, 144, 36, 110));
  assert(w.input(51600, 128, 36, 0));
  assert(w.control(51600, {Action::Beat, 0}, false));
  assert(w.state().loops && w.profile().loops[0].count == 1);
  assert(w.control(51601, {Action::Beat, 1}, true));
  assert(w.reset(51602));
  assert(w.advance(90000) && w.sounding() == 0 && w.state().loops == 0);
  std::puts("Contact and take overflow, rollback, recovery and panic passed");
}

static void clockTest(uint32_t rate) {
  Log log;
  Surface w(rate, Log::sink, &log);
  Profile p;
  p.pulse.tempo = 137;
  p.scene.parts[0].arp = true;
  w.attach(0, p);
  Frame origin = Frame(1) << 35;
  w.input(origin, 144, 48, 100);
  constexpr unsigned count = 2000;
  auto deadline = [&](Frame i) { return origin + (i * rate * 15 + 136) / 137; };
  for (Frame t = origin; t < deadline(count); t += 997)
    w.advance(t);
  w.advance(deadline(count) - 1);
  unsigned steps = 0, offs = 0;
  for (auto &e : log.events) {
    if (e.kind == Kind::Step)
      assert(e.frame == deadline(steps++));
    if (e.kind == Kind::Local && !e.data2)
      assert(e.frame == deadline(offs++) + (Frame(rate) * 54 + 684) / 685);
  }
  assert(steps == count && offs == count);
  w.detach(deadline(count));
  assert(!w.sounding());
}

static void stress() {
  Log log;
  Surface w(48000, Log::sink, &log);
  std::mt19937 gen(156);
  auto rng = [&](unsigned n) { return unsigned(gen() % n); };
  Frame t = 0;
  for (int round = 0; round < 100; ++round) {
    Profile p;
    p.count = 25 + rng(64);
    p.first = rng(129 - p.count);
    p.scene.split = p.first + p.count / 2;
    p.pedals = rng(4);
    assert(w.attach(t, p));
    w.latch(t, true);
    for (int j = 0; j < 800; ++j) {
      t += rng(1700);
      Byte n = p.first + rng(p.count);
      switch (rng(12)) {
      case 0:
        w.latch(t, rng(2));
        break;
      case 1:
        w.input(t, 176, 64 + rng(4), rng(2) * 127);
        break;
      case 2:
        w.control(t, {Action::Beat, int(rng(5))}, rng(2));
        break;
      case 3:
        w.control(t, {Action::Phrase, int(rng(4))}, rng(2));
        break;
      default:
        w.input(t, (rng(2) ? 144 : 128) + rng(2), n, 1 + rng(127));
        break;
      }
      w.key(n);
      if (j % 100 == 99)
        assert(valid(w.profile()));
    }
    w.reset(t);
    assert(!w.sounding() && valid(w.profile()));
    log.events.clear();
  }
  std::puts("80,000 seeded mixed actions passed");
}

int main() {
  profiles();
  capacity();
  for (uint32_t rate : {44100, 48000, 96000})
    clockTest(rate);
  std::puts("6000 sixteenth deadlines and 72% gates exact at 137 BPM, 44.1/48/96 kHz");
  stress();
  std::printf("Surface %zu B, event %zu B\n", sizeof(Surface), sizeof(Event));
}
