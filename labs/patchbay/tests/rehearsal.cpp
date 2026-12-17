#include "patchbay/studio.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <vector>

using namespace studio;
#define CHECK(expr)                                                                                \
  do {                                                                                             \
    if (!(expr)) {                                                                                 \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #expr);                              \
      std::abort();                                                                                \
    }                                                                                              \
  } while (0)
#define OK(expr) CHECK((expr) == Error::ok)
static Id make(Engine &e, Side side, Kind kind = Kind::audio) {
  return e.port(e.node(), side, kind, "fixture");
}
static void link(Wiring &w, Id a, Id b, bool enable = true) { OK(w.set({a, b}, enable)); }

struct Delay {
  float history[2]{};
  unsigned at = 0, length = 1;
  static void apply(void *ctx, Block &b, unsigned n, float g) {
    auto &d = *static_cast<Delay *>(ctx);
    for (unsigned i = 0; i < n; ++i) {
      float sample = b.pcm[i];
      b.pcm[i] += d.history[d.at] * g;
      d.history[d.at] = sample;
      d.at = (d.at + 1) % d.length;
    }
  }
};
static void seam() {
  for (unsigned n : {1, 2, 4, 48, 64})
    for (int mic = 0; mic < 3; ++mic) {
      Engine e;
      auto s = make(e, Side::source), m = make(e, Side::source), l = make(e, Side::sink),
           usb = make(e, Side::sink);
      auto &w = e.edit();
      link(w, s, l);
      link(w, s, usb);
      if (mic)
        link(w, m, usb);
      Delay room, echo;
      echo.length = 2;
      for (auto p : {s, usb})
        OK(w.chains[p].add({Kind::audio, Delay::apply, p == s ? &room : &echo, .5f}));
      OK(e.submit());
      float mid = mic == 2 ? .25f : .125f;
      float left[] = {.25f, .125f, 0, 0}, record[] = {.25f, mid, .125f, mid / 2};
      for (unsigned base = 0; base < 4; base += n) {
        OK(e.begin(n));
        if (!base)
          e.block(s).pcm[0] = .25f;
        if (base <= 1 && base + n > 1 && mic == 2)
          e.block(m).pcm[1 - base] = .125f;
        OK(e.run());
        for (unsigned i = 0; i < n; ++i) {
          CHECK(e.block(l).pcm[i] == (base + i < 4 ? left[base + i] : 0));
          CHECK(e.block(usb).pcm[i] == (base + i < 4 ? record[base + i] : 0));
        }
      }
      CHECK(e.effectCalls(s) == e.stats().ticks && e.effectCalls(usb) == e.stats().ticks);
    }
}
struct Loop {
  Id in, out;
  static void process(void *ctx, Engine &e) {
    const auto &self = *static_cast<Loop *>(ctx);
    for (unsigned i = 0; i < e.frames(); ++i)
      e.block(self.out).pcm[i] = e.block(self.in).pcm[i] * 2;
  }
};
static void growth() {
  Engine e;
  Loop loop{};
  auto owner = e.node(Loop::process, &loop);
  loop.in = e.port(owner, Side::sink, Kind::audio, "input");
  loop.out = e.port(owner, Side::source, Kind::audio, "output");
  Id pulse = make(e, Side::source), ear = make(e, Side::sink);
  auto &w = e.edit();
  link(w, pulse, loop.in);
  link(w, loop.out, loop.in);
  link(w, loop.out, ear);
  OK(e.submit());
  for (bool panic : {false, true}) {
    link(e.edit(), loop.out, loop.in);
    OK(e.submit());
    for (unsigned t = 0; t < 16; ++t) {
      OK(e.begin(48));
      if (!t)
        e.block(pulse).pcm[3] = .25f;
      OK(e.run());
      CHECK(e.block(ear).pcm[3] == std::ldexp(.5f, int(t)));
    }
    if (panic)
      e.panic();
    else {
      link(e.edit(), loop.out, loop.in, false);
      OK(e.submit());
    }
    OK(e.begin(48));
    OK(e.run());
    CHECK(e.block(ear).pcm[3] == 0);
    e.resume();
    OK(e.begin(48));
    OK(e.run());
    CHECK(e.block(ear).pcm[3] == 0);
  }
}
// At the edit boundary the automatic path forgets the previous impulse.
// An unrelated explicit Return still owes that impulse to its own listener.
static void catchLast() {
  Engine e;
  Loop loop{};
  auto n = e.node(Loop::process, &loop);
  loop.in = e.port(n, Side::sink, Kind::audio, "input");
  loop.out = e.port(n, Side::source, Kind::audio, "output");
  auto source = make(e, Side::source), sink = make(e, Side::sink);
  auto ret = e.addReturn(Kind::audio, "R");
  auto &w = e.edit();
  link(w, source, loop.in);
  link(w, loop.out, loop.in);
  link(w, source, ret.in);
  link(w, ret.out, sink);
  OK(e.submit());
  OK(e.begin(48));
  e.block(source).pcm[47] = .25f;
  OK(e.run());
  link(e.edit(), loop.out, loop.in, false);
  OK(e.submit());
  OK(e.begin(48));
  e.block(source).pcm[47] = -.5f;
  OK(e.run());
  CHECK(e.block(loop.in).pcm[47] == -.5f && e.block(sink).pcm[47] == .25f);
  OK(e.begin(48));
  OK(e.run());
  CHECK(e.block(sink).pcm[47] == -.5f);
}
static void pendingAndStorm() {
  Engine e;
  auto keys = make(e, Side::source, Kind::midi), out = make(e, Side::sink, Kind::midi);
  auto ret = e.addReturn(Kind::midi, "ret");
  auto &w = e.edit();
  link(w, keys, ret.in);
  link(w, ret.out, out);
  OK(e.submit());
  Event control{63, 0xb0, 74, 96, 2};
  OK(e.begin(64));
  OK(e.send(keys, control));
  OK(e.run());
  OK(e.begin(48));
  OK(e.run());
  CHECK(e.block(out).events[0].offset == 47 && e.stats().overruns == 1);
  OK(e.begin(64));
  OK(e.send(keys, control));
  OK(e.run());
  int ignored = 0;
  e.emergency([](void *data) { ++*static_cast<int *>(data); }, &ignored);
  e.panic();
  OK(e.edit().online(out, false));
  OK(e.submit());
  for (unsigned t = 0; t < 3; ++t) {
    OK(e.begin(64));
    OK(e.send(keys, control));
    OK(e.run());
    CHECK(!e.block(out).count && e.state({ret.out, out}) == State::pending);
  }
  CHECK(ignored == 1);
  link(e.edit(), ret.out, out, false);
  OK(e.submit());
  OK(e.edit().online(out, true));
  OK(e.submit());
  e.resume();
  OK(e.begin(64));
  OK(e.run());
  CHECK(!e.block(out).count && e.state({ret.out, out}) == State::off);
  link(e.edit(), ret.out, out);
  OK(e.submit());
  OK(e.begin(64));
  OK(e.run());
  CHECK(!e.block(out).count);
  OK(e.begin(64));
  for (unsigned i = 0; i < maxEvents; ++i)
    OK(e.send(keys, control));
  CHECK(e.send(keys, control) == Error::capacity);
  OK(e.run());
  CHECK(e.stats().dropped == 1);
  e.panic();
  e.resume();
  OK(e.begin(64));
  OK(e.run());
  CHECK(!e.block(out).count);
}
static void group() {
  auto panel = std::make_unique<Panel>();
  auto &p = *panel;
  auto &e = p.engine;
  p.edit();
  auto &w = *p.wiring;
  link(w, Keys, Kit);
  for (auto c : {Cable{Kick, Left}, Cable{Snare, Right}, Cable{RoomL, USB1}, Cable{RoomR, USB2}})
    link(w, c.from, c.to);
  OK(p.apply());
  auto owner = e.portInfo(Kick).owner;
  for (int i = 0; i < 4; ++i) {
    if (i == 2) {
      link(e.edit(), Snare, Right, false);
      link(w, Snare, USB4);
      OK(e.submit());
    }
    OK(p.command(Key, 36, 101));
    OK(p.command(Key, 38, 100));
    p.tick();
    CHECK(e.calls(owner) == unsigned(i + 1));
    for (unsigned f = 0; f < e.frames(); ++f) {
      CHECK(e.block(Kick).pcm[f] == e.block(Left).pcm[f]);
      CHECK(e.block(Snare).pcm[f] == e.block(i < 2 ? Right : USB4).pcm[f]);
      CHECK(!e.block(i < 2 ? USB4 : Right).pcm[f]);
      CHECK(e.block(RoomL).pcm[f] == e.block(USB1).pcm[f]);
      CHECK(e.block(RoomR).pcm[f] == e.block(USB2).pcm[f]);
    }
  }
  p.edit();
  link(w, Keys, A);
  link(w, Knob, A);
  link(w, VoiceA, Left);
  OK(p.insert(VoiceA, 0, Room, .4f, false));
  OK(p.apply());
  OK(p.command(Key, 60, 101));
  p.tick();
  OK(p.command(Colour, 64, 127));
  p.tick();
  OK(p.command(Key, 60, 0));
  p.tick();
  CHECK(p.instrument[0].voices[0].held && !p.instrument[0].voices[0].down);
  link(e.edit(), Knob, A, false);
  OK(e.submit());
  OK(p.command(Colour, 64, 0));
  p.tick();
  CHECK(p.instrument[0].voices[0].held);
  OK(p.command(Tone, 0, 3));
  p.tick();
  CHECK(e.state({VoiceA, Left}) == State::live && e.active().chains[VoiceA].count == 1);
  OK(p.command(QuietLocal));
  CHECK(p.silenceRequests == 0);
  OK(p.command(Resume));
  OK(p.command(Panic));
  CHECK(p.silenceRequests == 1);
  p.render(128);
  for (auto &bus : p.stream)
    for (float v : bus)
      CHECK(!v);
  OK(p.command(Resume));
  p.render(128);
  for (auto &bus : p.stream)
    for (float v : bus)
      CHECK(!v);
}
static void randomMatrix() {
  Engine e;
  std::mt19937 rand(4785);
  Id sources[8], sinks[8];
  for (auto &a : sources)
    a = make(e, Side::source);
  for (auto &b : sinks)
    b = make(e, Side::sink);
  bool on[8][8]{};
  for (int tick = 0; tick < 3000; ++tick) {
    auto &w = e.edit();
    for (unsigned j = 0; j < 3; ++j) {
      unsigned a = rand() % 8, b = rand() % 8;
      on[a][b] = !on[a][b];
      link(w, sources[a], sinks[b], on[a][b]);
    }
    OK(e.submit());
    OK(e.begin(tick % 2 ? 48 : 64));
    for (unsigned a = 0; a < 8; ++a)
      for (unsigned i = 0; i < e.frames(); ++i)
        e.block(sources[a]).pcm[i] = (int((a + i) % 21) - 10) * .125f;
    OK(e.run());
    for (unsigned b = 0; b < 8; ++b)
      for (unsigned i = 0; i < e.frames(); ++i) {
        float expected = 0;
        for (unsigned a = 0; a < 8; ++a)
          if (on[a][b])
            expected += (int((a + i) % 21) - 10) * .125f;
        CHECK(e.block(sinks[b]).pcm[i] == expected);
      }
  }
}
int main() {
  seam();
  growth();
  catchLast();
  pendingAndStorm();
  group();
  randomMatrix();
  std::puts("PASS · room seam, growing feedback, independent Return, external silence, kit slots, "
            "sustain, 3,000 rewires");
}
