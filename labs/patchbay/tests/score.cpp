#include "patchbay/engine.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <random>
#include <vector>
#include <algorithm>
#include <cstring>
using namespace patchbay;
#define CHECK(x)                                                                                   \
  do {                                                                                             \
    if (!(x)) {                                                                                    \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                 \
      std::abort();                                                                                \
    }                                                                                              \
  } while (false)
#define OK(x) CHECK((x) == Error::ok)
static Event note(int offset = 0, int key = 60, bool on = true) {
  return {uint8_t(offset), uint8_t(on ? 0x90 : 0x80), uint8_t(key), uint8_t(on ? 101 : 0), 3};
}
void gain(void *, Block &b, unsigned n, float g) {
  for (unsigned i = 0; i < n; ++i)
    b.pcm[i] *= g;
}
void add(void *, Block &b, unsigned n, float g) {
  for (unsigned i = 0; i < n; ++i)
    b.pcm[i] += g;
}
void transpose(void *, Block &b, unsigned, float k) {
  for (unsigned i = 0; i < b.count; ++i)
    b.events[i].a += int(k);
}
void chord(void *, Block &b, unsigned, float) {
  Block out;
  for (unsigned i = 0; i < b.count; ++i)
    for (int delta : {2, 6, 9}) {
      auto e = b.events[i];
      e.a += delta;
      out.push(e);
    }
  b = out;
}
void repeat(void *, Block &b, unsigned n, float offset) {
  for (int i = int(n) - 1; i >= int(offset); --i)
    b.pcm[i] += 0.5f * b.pcm[i - int(offset)];
}
Id out(Engine &e, Kind k = Kind::midi) { return e.port(e.node(), Side::source, k, "source"); }
Id in(Engine &e, Kind k = Kind::midi) { return e.port(e.node(), Side::sink, k, "sink"); }
void wire(Wiring &w, Id a, Id b, bool original = false) { OK(w.set({a, b, original}, true)); }
void tick(Engine &e) {
  OK(e.begin(48));
  OK(e.run());
}

void timing(unsigned n) {
  Engine e;
  Id take = out(e), knob = out(e), board = out(e), glass = in(e), recorder = in(e);
  auto &w = e.edit();
  for (Id p : {take, knob, board})
    wire(w, p, glass);
  wire(w, knob, recorder);
  OK(e.submit());
  CHECK(e.state({take, glass}) == State::off);
  CHECK(e.state({take, glass}, true) == State::live);
  struct Row {
    uint8_t frame;
    Id from;
    Event event;
  };
  Row rows[] = {{4, take, note()},
                {8, take, {0, 0xb0, 74, 32}},
                {20, knob, {0, 0xb0, 74, 96}},
                {24, take, note(0, 60, false)},
                {24, take, note()},
                {40, board, {0, 0xb0, 74, 48}},
                {48, take, note(0, 60, false)}};
  unsigned total = 0, recorded = 0;
  for (unsigned start = 0; start < 64; start += n) {
    OK(e.begin(std::min(n, 64 - start)));
    // Interleave distinct writers deliberately.
    for (Id src : {board, knob, take})
      for (auto r : rows)
        if (r.frame >= start && r.frame < start + n && r.from == src) {
          r.event.offset = r.frame - start;
          OK(e.send(src, r.event));
        }
    OK(e.run());
    auto &b = e.block(glass);
    for (unsigned i = 0; i < b.count; ++i) {
      CHECK(total < 7);
      auto r = rows[total++];
      auto a = b.events[i];
      CHECK(a.origin == r.from && start + a.offset == r.frame && a.status == r.event.status &&
            a.a == r.event.a && a.b == r.event.b && a.cable == r.event.cable);
    }
    recorded += e.block(recorder).count;
  }
  CHECK(total == 7 && recorded == 1 && e.stats().frames == 64);
}
void split() {
  Engine e;
  Id keys = out(e), synth = in(e), take = in(e);
  auto &w = e.edit();
  wire(w, keys, synth);
  wire(w, keys, take, true);
  OK(w.chains[keys].add({Kind::midi, chord}));
  OK(w.chains[synth].add({Kind::midi, transpose, nullptr, 12}));
  OK(e.submit());
  for (bool on : {true, false}) {
    OK(e.begin(48));
    OK(e.send(keys, note(2, 60, on)));
    OK(e.run());
    auto &a = e.block(synth), &b = e.block(take);
    CHECK(a.count == 3 && b.count == 1 && b.events[0].a == 60);
    CHECK(a.events[0].a == 74 && a.events[1].a == 78 && a.events[2].a == 81 &&
          a.events[2].attack() == on);
  }
  CHECK(e.effectCalls(keys) == 2 && e.effectCalls(synth) == 2);
}
void cables() {
  for (int test = 0; test < 3; ++test) {
    Engine e;
    auto p = out(e), glass = in(e), brass = in(e), rec = in(e);
    auto &w = e.edit();
    wire(w, p, glass);
    wire(w, p, rec);
    OK(e.submit());
    int got[3]{};
    for (unsigned i = 0; i < 6; ++i) {
      OK(e.begin(48));
      OK(e.send(p, note(1, 60, !(i % 2))));
      if (!i && test) {
        auto &m = e.edit();
        OK(m.set({p, glass}, false));
        if (test == 2)
          wire(m, p, brass);
        OK(e.submit());
        CHECK(e.state({p, glass}) == State::live);
      }
      OK(e.run());
      got[0] += e.block(glass).count;
      got[1] += e.block(brass).count;
      got[2] += e.block(rec).count;
    }
    CHECK(got[0] == (test ? 1 : 6) && got[1] == (test == 2 ? 5 : 0) && got[2] == 6);
    wire(e.edit(), p, glass);
    OK(e.submit());
    tick(e);
    CHECK(!e.block(glass).count);
  }
}
void room() {
  for (int level = 0; level < 3; ++level) {
    Engine e;
    auto synth = out(e, Kind::audio), mic = out(e, Kind::audio), amp = in(e, Kind::audio),
         usb = in(e, Kind::audio);
    auto &w = e.edit();
    wire(w, synth, amp);
    wire(w, synth, usb);
    if (level)
      wire(w, mic, usb);
    OK(w.chains[synth].add({Kind::audio, repeat, nullptr, 1}));
    OK(w.chains[usb].add({Kind::audio, repeat, nullptr, 2}));
    OK(e.submit());
    OK(e.begin(4));
    e.block(synth).pcm[0] = 0.25f;
    e.block(mic).pcm[1] = level == 2 ? 0.125f : 0;
    OK(e.run());
    float mid = level == 2 ? 0.25f : 0.125f;
    float a[] = {.25f, .125f, 0, 0}, b[] = {.25f, mid, .125f, mid / 2};
    for (int i = 0; i < 4; ++i) {
      CHECK(e.block(amp).pcm[i] == a[i]);
      CHECK(e.block(usb).pcm[i] == b[i]);
    }
    CHECK(e.effectCalls(synth) == 1 && e.effectCalls(usb) == 1);
    auto &m = e.edit();
    wire(m, mic, usb);
    m.chains[synth] = Chain{};
    m.chains[usb] = Chain{};
    OK(m.chains[usb].add({Kind::audio, gain, nullptr, 0.5f}));
    OK(e.submit());
    OK(e.begin(48));
    e.block(mic).pcm[0] = e.block(synth).pcm[0] = .75f;
    OK(e.run());
    CHECK(e.original(usb).pcm[0] == 1.5f && e.block(usb).pcm[0] == .75f);
  }
}
void stereo() {
  Engine e;
  auto k = Kind::audio;
  auto l = out(e, k), r = out(e, k), a = in(e, k), b = in(e, k);
  auto &w = e.edit();
  wire(w, l, a);
  wire(w, r, b);
  OK(e.submit());
  auto check = [&](float x, float y, float right = -.5f) {
    OK(e.begin(48));
    std::fill_n(e.block(l).pcm, 48, .25f);
    std::fill_n(e.block(r).pcm, 48, right);
    OK(e.run());
    for (int i = 0; i < 48; ++i)
      CHECK(e.block(a).pcm[i] == x && e.block(b).pcm[i] == y);
  };
  check(.25f, -.5f);
  check(.25f, 0, 0);
  check(.25f, -.5f);
  e.edit().count = 0;
  wire(w, r, a);
  wire(w, l, b);
  OK(e.submit());
  check(-.5f, .25f);
  e.edit().set({l, b}, false);
  OK(e.submit());
  check(-.5f, 0);
  wire(e.edit(), r, b);
  OK(e.submit());
  check(-.5f, -.5f);
  wire(e.edit(), l, a);
  OK(e.submit());
  check(-.25f, -.5f);
  e.edit().count = 0;
  wire(w, l, a);
  for (auto f : {gain, add})
    OK(w.chains[l].add({k, f, nullptr, 2}));
  for (auto f : {add, gain})
    OK(w.chains[a].add({k, f, nullptr, 3}));
  OK(e.submit());
  check(16.5f, 0);
  OK(e.edit().chains[l].move(0, 1));
  OK(e.submit());
  check(22.5f, 0);
  OK(e.edit().chains[l].remove(0));
  OK(e.submit());
  check(10.5f, 0);
  e.edit().chains[l].fx[0].bypass = true;
  OK(e.submit());
  check(9.75f, 0);
}

struct Flow {
  Id from, to;
  bool copy;
  int extra = 1;
};
void relay(void *ctx, Engine &e) {
  auto &r = *static_cast<Flow *>(ctx);
  auto &s = e.block(r.from);
  auto &d = e.block(r.to);
  if (r.copy)
    for (unsigned j = 0; j < s.count; ++j)
      for (int i = 0; i < r.extra; ++i)
        d.push(s.events[j]);
  else if (e.portInfo(r.from).kind == Kind::midi) {
    for (unsigned j = 0; j < s.count; ++j)
      d.pcm[s.events[j].offset] = float(s.events[j].a);
  } else
    for (unsigned j = 0; j < e.frames(); ++j)
      if (s.pcm[j])
        d.push(note(j, int(s.pcm[j])));
}
void feedback(bool manual, bool panic) {
  Engine e;
  int quiet = 0;
  e.emergency([](void *c) { ++*static_cast<int *>(c); }, &quiet);
  Flow s{}, d{};
  auto sn = e.node(relay, &s), dn = e.node(relay, &d);
  s.from = e.port(sn, Side::sink, Kind::midi, "synth");
  s.to = e.port(sn, Side::source, Kind::audio, "sound");
  d.from = e.port(dn, Side::sink, Kind::audio, "mic");
  d.to = e.port(dn, Side::source, Kind::midi, "gate");
  auto mic = out(e, Kind::audio), keys = out(e), rec = in(e);
  auto ret = e.addReturn(Kind::midi, "return");
  auto &w = e.edit();
  wire(w, keys, s.from);
  wire(w, s.to, d.from);
  Id last = manual ? ret.out : d.to;
  if (manual)
    wire(w, d.to, ret.in);
  wire(w, last, s.from);
  OK(e.submit());
  OK(e.begin(48));
  OK(e.send(keys, note(4)));
  OK(e.run());
  CHECK(e.block(d.to).events[0].a == 60 && e.block(s.from).count == 1);
  CHECK(e.state({last, s.from}) == (manual ? State::live : State::delayed));
  CHECK(e.delays() == unsigned(!manual));
  wire(e.edit(), keys, rec);
  OK(e.submit());
  tick(e);
  CHECK(e.block(s.from).count == 1 && e.block(s.from).events[0].offset == 4);
  if (panic) {
    e.panic();
    CHECK(e.muted() && quiet == 1);
    OK(e.edit().set({keys, rec}, false));
    OK(e.submit());
    for (int n : {62, 64, 65}) {
      OK(e.begin(48));
      OK(e.send(keys, note(2, n)));
      OK(e.run());
      CHECK(!e.block(s.from).count && !e.block(d.to).count && e.block(s.to).pcm[2] == 0);
      CHECK(e.state({keys, rec}) == State::off);
    }
    e.resume();
    tick(e);
    CHECK(!e.block(s.from).count);
    OK(e.begin(48));
    OK(e.send(keys, note(3, 67)));
    OK(e.run());
    CHECK(e.block(s.from).count == 1 && e.block(s.from).events[0].a == 67);
    tick(e);
    CHECK(e.block(s.from).count == 1 && e.block(s.from).events[0].a == 67);
    return;
  }
  // C was waiting. Replace just the input to the detector.
  OK(e.edit().set({s.to, d.from}, false));
  wire(w, mic, d.from);
  OK(e.submit());
  OK(e.begin(48));
  e.block(mic).pcm[3] = 67;
  OK(e.run());
  CHECK(!e.delays());
  CHECK(e.block(s.from).count == 1 && e.block(s.from).events[0].a == (manual ? 60 : 67));
  tick(e);
  CHECK(e.block(s.from).count == unsigned(manual));
  if (manual)
    CHECK(e.block(s.from).events[0].a == 67);
}
void audioReturn() {
  Engine e;
  Id a = out(e, Kind::audio), b = in(e, Kind::audio);
  auto r = e.addReturn(Kind::audio, "A");
  auto &w = e.edit();
  wire(w, a, r.in);
  wire(w, r.out, b);
  OK(e.submit());
  for (bool panic : {false, true}) {
    OK(e.begin(48));
    e.block(a).pcm[2] = .75f;
    OK(e.run());
    CHECK(e.block(b).pcm[2] == 0);
    if (panic) {
      e.panic();
      e.resume();
    }
    tick(e);
    CHECK(e.block(b).pcm[2] == (panic ? 0.f : .75f));
  }
}
void storm() {
  Engine e;
  Flow f{0, 0, true, 2};
  auto n = e.node(relay, &f);
  f.from = e.port(n, Side::sink, Kind::midi, "in");
  f.to = e.port(n, Side::source, Kind::midi, "out");
  auto p = out(e), safe = out(e), ear = in(e);
  auto &w = e.edit();
  wire(w, p, f.from);
  wire(w, f.to, f.from);
  wire(w, safe, ear);
  OK(e.submit());
  OK(e.begin(48));
  OK(e.send(p, note()));
  OK(e.run());
  for (int i = 0; i < 48; ++i) {
    OK(e.begin(48));
    OK(e.send(safe, note(2, 64, false)));
    OK(e.run());
    CHECK(e.block(ear).count == 1 && e.block(ear).events[0].release());
  }
  CHECK(e.stats().highWater == maxEvents && e.stats().dropped > 0);
  const unsigned lost = e.stats().dropped;
  OK(e.edit().set({f.to, f.from}, false));
  OK(e.submit());
  tick(e);
  CHECK(e.block(f.from).count == 0);
  wire(e.edit(), f.to, f.from);
  OK(e.submit());
  OK(e.begin(48));
  OK(e.send(p, note()));
  OK(e.run());
  for (unsigned t = 0; t < 12; ++t)
    tick(e);
  CHECK(e.block(f.from).count == maxEvents);
  e.panic();
  tick(e);
  CHECK(!e.block(f.from).count && e.muted());
  e.resume();
  tick(e);
  CHECK(!e.block(f.from).count);
  std::printf(
      "Storm: %u drops, high water %u, 48/48 independent releases, cut and Panic within one tick\n",
      lost, e.stats().highWater);
}
void devices() {
  Engine e;
  Id p = out(e), ext = in(e), glass = in(e), rec = in(e);
  auto &w = e.edit();
  wire(w, p, glass);
  wire(w, p, rec);
  OK(w.online(ext, false));
  OK(e.submit());
  for (int i = 0; i < 4; ++i) {
    if (i == 1) {
      OK(e.edit().set({p, glass}, false));
      wire(w, p, ext);
      OK(e.submit());
    }
    if (i == 3) {
      OK(e.edit().online(ext, true));
      OK(e.submit());
    }
    OK(e.begin(48));
    OK(e.send(p, note(3, 60 + i)));
    OK(e.run());
    CHECK(e.block(glass).count == unsigned(i == 0) && e.block(rec).count == 1);
    CHECK(e.block(ext).count == unsigned(i == 3));
    if (i == 1 || i == 2)
      CHECK(e.state({p, ext}) == State::pending);
  }
  OK(e.edit().online(p, false));
  OK(e.submit());
  tick(e);
  OK(e.edit().online(p, true));
  OK(e.submit());
  OK(e.begin(48));
  CHECK(e.send(p, note(), 0) == Error::stale);
  OK(e.run());
  CHECK(!e.block(ext).count);
}
void limits() {
  Engine e;
  Id a = out(e), b = in(e), c = in(e, Kind::audio);
  CHECK(e.begin(0) == Error::window && e.begin(65) == Error::window);
  wire(e.edit(), a, b);
  OK(e.submit());
  wire(e.edit(), a, c);
  CHECK(e.submit() == Error::kind);
  wire(e.edit(), b, a);
  CHECK(e.submit() == Error::direction);
  wire(e.edit(), none, b);
  CHECK(e.submit() == Error::port);
  e.edit().chains[b].count = maxInserts + 1;
  CHECK(e.submit() == Error::chain);
  OK(e.begin(48));
  CHECK(e.send(a, note(48)) == Error::window);
  CHECK(e.begin(4) == Error::busy);
  OK(e.send(a, note()));
  OK(e.run());
  CHECK(e.block(b).count == 1 && e.stats().rejected == 4);
  CHECK(e.run() == Error::busy);
  Engine full;
  for (unsigned i = 0; i <= maxDelays; ++i) {
    Id n = full.node();
    full.port(n, Side::source, Kind::midi, "x");
    full.port(n, Side::sink, Kind::midi, "y");
  }
  for (unsigned i = 0; i <= maxDelays; ++i) {
    wire(full.edit(), Id(i * 2), Id(i * 2 + 1));
    CHECK(full.submit() == (i == maxDelays ? Error::capacity : Error::ok));
  }
  tick(full);
  CHECK(full.delays() == maxDelays);
}
int main() {
  for (unsigned n : {1, 8, 24, 48, 64})
    timing(n);
  split();
  cables();
  room();
  stereo();
  devices();
  limits();
  storm();
  audioReturn();
  for (bool manual : {false, true})
    for (bool panic : {false, true})
      feedback(manual, panic);
  std::printf("PASS · MIDI order, insert order, dry tap, cable cuts, mono mix, swap, pending, "
              "generations, invalid edits, overload, feedback, Panic. Engine %zu bytes\n",
              sizeof(Engine));
}
