// Fixed16 VM consumers. No host audio device, file, microphone or playback.
#include "dsp/rack.hpp"
#include "control.hpp"
#include "fixture.hpp"
#include "mini/sequencer.hpp"
#include <cassert>
#include <cstdio>

namespace {
using namespace dsp;
using namespace sweep;
void addProgram(Rack &r, const std::string &text) {
  if (!r.add(text)) {
    fprintf(stderr, "%s\n", r.error.c_str());
    std::abort();
  }
}
void healthy(const Rack &r) {
  for (auto &p : r.parts)
    assert(!p.disabled && p.vm->trace().fault == Fault::None);
}
uint32_t mix(uint32_t hash, Sample x) { return (hash ^ uint16_t(x)) * 16777619u; }

// Watch the actual instruction that reads colour, not just the value after a block.
uint32_t rehearsal(int width) {
  const Event score[] = {{4, Event::On, 1, 1, 60, 101},  {8, Event::CC, 1, 1, 74, 32},
                         {20, Event::CC, 1, 1, 74, 96},  {24, Event::Off, 1, 1, 60},
                         {24, Event::On, 1, 1, 60, 101}, {40, Event::CC, 1, 1, 74, 48},
                         {48, Event::Off, 1, 1, 60}};
  Rack r;
  addProgram(r, ensemble);
  unsigned attacks = 0, controls = 0, releases = 0, reads = 0, tail = 0;
  uint32_t hash = 2166136261u;
  int readAt[3] = {-1, -1, -1};
  for (int base = 0; base < 24000; base += width) {
    int n = std::min(width, 24000 - base);
    std::vector<Event> ev;
    for (auto e : score)
      if (e.frame >= base && e.frame < base + n) {
        e.frame -= base;
        controls += e.type == Event::CC;
        ev.push_back(e);
      }
    assert(r.begin(n, nullptr, ev));
    while (r.active() && base < 64) {
      auto &p = r.parts[r.current];
      const auto &v = *p.vm;
      int f = base + r.frame;
      auto tr = v.trace();
      if (p.name == "Glass" && tr.hook == Hook::Attack && tr.pc == v.program().entry("attack")) {
        assert(f == (attacks == 0 ? 4 : 24));
        if (attacks == 1)
          assert(r.instruments[0].voices[0].mode == Voice::Tail);
        ++attacks;
      }
      if (p.name == "Glass" && tr.hook == Hook::Sample) {
        auto inst = v.program().code.at(tr.pc);
        if (inst.op == Op::mul && inst.b == colourReg && f >= 8 && f < 64) {
          int id = f < 20 ? 0 : f < 40 ? 1 : 2;
          const int raw[] = {32, 96, 48};
          if (readAt[id] < 0)
            readAt[id] = f;
          assert(fromWord(v.state().r[colourReg]) == encode(raw[id] / 127.));
          ++reads;
        }
        // The two releases lower two different gates, including the off/on tie.
        if (tr.pc == v.program().entry("sample") &&
            ((p.voice == 0 && f == 24) || (p.voice == 1 && f == 48))) {
          assert(r.instruments[0].voices[p.voice].mode == Voice::Tail);
          ++releases;
        }
      }
      r.step();
    }
    assert(r.run());
    healthy(r);
    for (int i = 0; i < n; ++i) {
      Sample v = encode(r.output(0, i));
      hash = mix(hash, v);
      if (base + i > 48 && v != 0)
        ++tail;
    }
  }
  for (unsigned j = 1; j < r.parts.size(); ++j)
    assert(r.parts[j].asleep && fromWord(r.parts[j].vm->state().r[colourReg]) == encode(48. / 127));
  assert(readAt[0] == 8 && readAt[1] == 20 && readAt[2] == 40);
  assert(attacks == 2 && releases == 2 && controls == 3 && reads && tail > 0);
  printf("test,seven,%d,%u,%u,%u,%d,%d,%d,%u,%u,%08x\n", width, attacks, releases, controls,
         readAt[0], readAt[1], readAt[2], reads, tail, hash);
  return hash;
}

// Swap only the two @part declarations. Peek at the same shared cell as Glass
// immediately before its lookup, then compare the reading across block boundaries.
std::vector<Sample> lfo(bool first) {
  std::string src = ensemble;
  auto p = src.find("@part Pulse"), g = src.find("@part Glass");
  if (!first)
    src = src.substr(0, p) + src.substr(g) + src.substr(p, g - p);
  Rack r;
  addProgram(r, src);
  std::vector<Sample> seen;
  for (int i = 0; i < 32; ++i) {
    Event note{0, Event::On, 1, 1, 60, 101};
    assert(r.begin(48, nullptr, std::span<const Event>(&note, i == 0)));
    while (r.active()) {
      auto &part = r.parts[r.current];
      auto &vm = *part.vm;
      auto t = vm.trace();
      if (part.name == "Glass" && t.hook == Hook::Sample) {
        auto op = vm.program().code.at(t.pc);
        if (op.op == Op::lkp_arr && op.a == 1) {
          Sample cell = r.shared[2][0];
          r.step();
          auto value = fromWord(vm.state().r[Out]);
          assert(value == cell);
          seen.push_back(value);
          continue;
        }
      }
      r.step();
    }
    healthy(r);
  }
  assert(seen.size() == 1536);
  return seen;
}

struct Digest {
  uint32_t left = 2166136261u, right = 2166136261u;
  int64_t early = 0, late = 0;
  bool operator==(const Digest &) const = default;
};
// An isolated Glass -> Echo -> balance bus from beat 13. Only the two actual
// parameters are addressed. No broadcast CC74 to Echo's identically named CC.
template <class State>
Digest bus(const std::vector<Write> &writes, const std::vector<mini::Output> &notes, int width,
           const char *policy) {
  Rack glass, echo;
  addProgram(glass, ensemble);
  addProgram(echo, delay);
  State state;
  Inbox in;
  Digest digest;
  unsigned first = 288000, end = 441600;
  size_t cursor = 0;
  while (writes[cursor].frame < first) {
    state.write(writes[cursor++]);
    for (int i = 0; i < slew; ++i)
      state.tick();
  }
  Values last{-1, -1, 0};
  for (unsigned base = first; base < end; base += width) {
    unsigned n = std::min(unsigned(width), end - base);
    while (cursor < writes.size() && writes[cursor].frame < base + n)
      assert(in.push(writes[cursor++], base) == Inbox::accepted);
    std::vector<Event> synth, fx;
    Values window[64];
    render(in, state, base, n, [&](unsigned i, Values v) {
      window[i] = v;
      if (last.colour != v.colour)
        synth.push_back({int(i), Event::Control, 1, 1, glass.parts[1].definition, colourReg,
                         v.colour / 10000.});
      if (last.feedback != v.feedback)
        fx.push_back({int(i), Event::Control, 1, 1, echo.parts[0].definition, feedbackReg,
                      v.feedback / 10000.});
      last = v;
    });
    for (auto m : notes)
      if (m.frame >= base && m.frame < base + n)
        synth.push_back(
            {int(m.frame - base), m.midi.on() ? Event::On : Event::Off, 1, 1, m.midi.a, m.midi.b});
    std::stable_sort(synth.begin(), synth.end(), [](auto a, auto b) { return a.frame < b.frame; });
    assert(glass.begin(n, nullptr, synth) && glass.run());
    Sample input[64];
    for (unsigned i = 0; i < n; ++i)
      input[i] = encode(glass.output(0, i));
    const Sample *channels[Channels] = {input};
    assert(echo.begin(n, nullptr, fx, channels) && echo.run());
    healthy(glass);
    healthy(echo);
    for (unsigned j = 1; j < glass.parts.size(); ++j)
      assert(std::abs(glass.parts[j].vm->value(colourReg) - window[n - 1].colour / 10000.) <
             0.00004);
    assert(std::abs(echo.parts[0].vm->value(feedbackReg) - window[n - 1].feedback / 10000.) <
           0.00004);
    for (unsigned i = 0; i < n; ++i) {
      double pan = window[i].pan / 10000.;
      Sample l = scale(encode(echo.output(0, i)), encode((1 - pan) / 2));
      Sample r = scale(encode(echo.output(1, i)), encode((1 + pan) / 2));
      digest.left = mix(digest.left, l);
      digest.right = mix(digest.right, r);
      int difference = std::abs(int(l)) - std::abs(int(r));
      if (base + i < 302400)
        digest.early += difference;
      if (base + i >= 403200)
        digest.late += difference;
    }
  }
  assert(digest.early > 0 && digest.late < 0);
  printf("test,bus,%s,%d,%08x,%08x,%lld,%lld\n", policy, width, digest.left, digest.right,
         (long long)digest.early, (long long)digest.late);
  return digest;
}
} // namespace

void testRack(const std::vector<sweep::Write> &w, const std::vector<mini::Output> &notes) {
  auto h = rehearsal(64);
  for (int width : {24, 48})
    assert(h == rehearsal(width));
  auto current = lfo(true), previous = lfo(false);
  assert(current[0] != 0 && previous[0] == 0);
  unsigned changes = 0;
  for (unsigned i = 0; i < current.size(); ++i) {
    if (i)
      assert(previous[i] == current[i - 1]);
    changes += previous[i] != current[i];
    if (i < 96 || i == 1535)
      printf("lfo,%u,%d,%d\n", i, current[i], previous[i]);
  }
  assert(changes > 1);
  printf("test,pulse,%u,%u\n", unsigned(current.size()), changes);
  auto step = bus<Hold>(w, notes, 48, "step");
  auto smooth = bus<Linear>(w, notes, 48, "linear");
  assert(step != smooth);
  for (int width : {47, 64}) {
    assert(step == bus<Hold>(w, notes, width, "step"));
    assert(smooth == bus<Linear>(w, notes, width, "linear"));
  }
}
