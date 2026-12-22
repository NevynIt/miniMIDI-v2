#pragma once
#include "engine.hpp"
#include "voices.hpp"
#include <algorithm>
#include <cstring>

namespace mm159 {
struct Demand {
  size_t reservedBytes, bytesPerPage, bytesPerVoice;
  unsigned pages, voices, draining, vmVoices;
};
struct Event {
  uint64_t frame;
  uint8_t slot, status, a, b;
};
struct Stereo {
  Sample left, right;
};

// One music owner. Event or activation at the cursor affects the next sample.
// Pages own both patch bytes and history. Voices retain page indices until done.
template <unsigned N = 8, unsigned P = 6> class Rack {
  static_assert(N <= 64 && P > 0 && P <= 80);
  struct Page {
    Patch patch{};
    State effects[2]{};
    unsigned slot = 0, tail = 0;
    bool current = false;
  };
  struct Osc {
    State state{};
    unsigned index = 0, env = 0, age = 0;
  };
  using Pool = Bank<N>;
  Pool pool{Pool::factory(sizeof(Page)), P * sizeof(Page), false};
  Page pages[P]{};
  Osc osc[N]{};
  uint64_t now = 0;
  unsigned volume[17]{};
  Sound assignment[17]{};
  Mode mode = Mode::multi;
  static constexpr unsigned Fade = 128;
  int current(unsigned s) const {
    for (unsigned j = 0; j < P; j++)
      if (pages[j].current && pages[j].slot == s)
        return int(j);
    return -1;
  }
  bool live(unsigned j) const {
    for (unsigned i = 0; i < N; i++)
      if (pool.voices()[i].id && osc[i].index == j)
        return true;
    return false;
  }
  static Status convert(Result r) {
    if (r == Result::ok)
      return Status::ok;
    if (r == Result::disable_another)
      return Status::memory;
    if (r == Result::insufficient_voices)
      return Status::voices;
    return Status::invalid;
  }
  void reclaim() {
    for (unsigned j = 0; j < P; j++) {
      auto &p = pages[j];
      if (p.slot && !p.current && !p.tail && !live(j))
        p.slot = 0;
    }
  }

public:
  Rack() {
    for (auto &v : volume)
      v = 110;
    assignment[10] = Sound::Kit;
    load(1, Sound::Tines);
  }
  Sound assigned(unsigned s) const { return s && s <= 16 ? assignment[s] : Sound::External; }
  Status enable(unsigned s) {
    if (!s || s > 16)
      return Status::invalid;
    return pool.loaded(s) ? Status::ok : load(s, assignment[s]);
  }
  uint64_t frame() const { return now; }
  const auto &voices() const { return pool.voices(); }
  const auto &layout() const { return pool.assignments(); }
  const Patch *applied(unsigned s) const {
    int j = current(s);
    return j < 0 ? nullptr : &pages[j].patch;
  }
  const Patch *sounding(unsigned voiceIndex) const {
    return voiceIndex < N && voices()[voiceIndex].id ? &pages[osc[voiceIndex].index].patch
                                                     : nullptr;
  }
  Demand demand() const {
    Demand d{sizeof(*this), sizeof(Page), sizeof(Osc) + sizeof(typename Pool::Voice), 0, 0, 0, 0};
    for (auto &p : pages)
      if (p.slot) {
        ++d.pages;
        d.draining += !p.current;
      }
    for (unsigned i = 0; i < N; i++)
      if (auto p = sounding(i)) {
        ++d.voices;
        d.vmVoices += p->voice.kind == VM;
      }
    return d;
  }
  Status configure(unsigned s, unsigned minimum, unsigned limit) {
    return convert(pool.configure(s, minimum, limit));
  }
  // Declared single mode explicitly cuts other slots on successful activation.
  // A replacement in the same slot always preserves the old notes.
  Status load(unsigned s, Sound sound) {
    auto patch = stock(sound);
    return patch ? select(s, *patch, mode) : Status::unavailable;
  }
  Status load(unsigned s, const void *bytes, size_t size) {
    if (!bytes || size != sizeof(Patch))
      return Status::malformed;
    Patch p;
    std::memcpy(&p, bytes, sizeof p);
    return load(s, p);
  }
  Status load(unsigned s, const Patch &p) { return select(s, p, mode); }
  Status select(unsigned s, const Patch &p, Mode next) {
    if (!s || s > 16 || (next != Mode::multi && next != Mode::single))
      return Status::invalid;
    auto good = validate(p);
    if (good != Status::ok)
      return good;
    int old = current(s), dst = -1;
    bool retiring = false;
    for (unsigned j = 0; j < P; j++) {
      auto &page = pages[j];
      if (!page.slot || (next == Mode::single && page.slot != s) ||
          ((int(j) == old || !page.current) && !page.tail && !live(j))) {
        dst = int(j);
        break;
      }
      retiring |= !page.current || int(j) == old;
    }
    if (dst < 0)
      return retiring ? Status::draining : Status::memory;
    auto result = pool.select(s, next);
    if (result != Result::ok)
      return convert(result);
    mode = next;
    assignment[s] = Sound::External;
    for (unsigned i = 0; i < unsigned(Sound::Count); ++i)
      if (&p == stock(Sound(i)))
        assignment[s] = Sound(i);
    if (next == Mode::single)
      for (auto &page : pages)
        if (page.slot != s)
          page.slot = 0, page.current = false;
    if (old >= 0)
      pages[old].current = false;
    auto &dest = pages[dst];
    dest.patch = p;
    dest.effects[0] = {};
    dest.effects[1] = {};
    dest.slot = s;
    dest.current = true;
    dest.tail = 0;
    reclaim();
    return Status::ok;
  }
  void disable(unsigned s) {
    pool.disable(s);
    for (auto &p : pages)
      if (p.slot == s) {
        p.slot = 0;
        p.current = false;
      }
  }
  void releaseSlot(unsigned s, bool cut = false) {
    pool.releaseSlot(s, cut);
    if (cut)
      for (auto &page : pages)
        if (page.slot == s) {
          page.tail = 0;
          page.effects[0] = {};
          page.effects[1] = {};
        }
    reclaim();
  }
  void panic() {
    pool.panic();
    for (auto &p : pages) {
      if (!p.current)
        p.slot = 0;
      p.tail = 0;
      p.effects[0] = {};
      p.effects[1] = {};
    }
  }
  Status send(Event e) {
    if (e.frame != now)
      return Status::time;
    unsigned s = e.slot, a = e.a, b = e.b;
    if (!s || s > 16 || a > 127 || b > 127)
      return Status::invalid;
    unsigned type = e.status & 0xf0;
    if (type == 0x80 || (type == 0x90 && !b)) {
      pool.off(s, a);
      return Status::ok;
    }
    if (type == 0x90) {
      auto id = pool.on(s, a, b);
      if (!id)
        return pool.loaded(s) ? Status::busy : Status::disabled;
      for (unsigned i = 0; i < N; i++)
        if (voices()[i].id == id) {
          unsigned idx = unsigned(current(s));
          auto &v = osc[i];
          v.index = idx;
          v.env = 0;
          v.age = 0;
          detail::attack(v.state, pages[idx].patch.voice, a);
          break;
        }
      reclaim();
      return Status::ok;
    }
    if (type == 0xc0)
      return load(s, Sound(a));
    if (type != 0xb0)
      return Status::unsupported;
    if (!pool.loaded(s))
      return Status::disabled;
    if (a == 120 || a == 123)
      releaseSlot(s, a == 120);
    else if (a == 64)
      pool.pedal(s, b >= 64);
    else if (a == 7)
      volume[s] = b;
    else {
      auto &p = pages[current(s)].patch;
      if (a == 74)
        p.colour = b;
      else if (a == 10)
        p.pan = b;
      else if (a == 71)
        p.amount[0] = b;
      else if (a == 72)
        p.amount[1] = b;
      else
        return Status::unsupported;
    }
    return Status::ok;
  }
  Stereo tick() {
    int32_t mix[P]{};
    bool fed[P]{};
    for (unsigned i = 0; i < N; i++) {
      const auto &key = voices()[i];
      if (!key.id)
        continue;
      auto &oscState = osc[i];
      unsigned j = oscState.index;
      auto &p = pages[j].patch;
      bool drum = p.voice.kind == Drum;
      unsigned &env = oscState.env;
      bool decay = drum && oscState.age >= 64;
      if ((!drum && key.release) || decay) {
        unsigned step = drum && oscState.state.r[7] == 2 ? 2 : 1;
        env = env > step ? env - step : 0;
        if (!env) {
          pool.finish(key.id);
          continue;
        }
      } else
        env = std::min(4096u, env + 64);
      if (drum)
        ++oscState.age;
      const auto tone = detail::synth(oscState.state, p.voice, p.colour);
      mix[j] += ((int32_t(tone) * int(env)) >> 12) * int(key.velocity) >> 8;
      fed[j] = true;
    }
    int32_t left = 0, right = 0;
    for (unsigned j = 0; j < P; j++) {
      auto &page = pages[j];
      if (!page.slot)
        continue;
      if (fed[j])
        page.tail = Fade;
      else if (!page.tail) {
        if (!page.current)
          page.slot = 0;
        continue;
      }
      auto &p = page.patch;
      Sample x = clip(mix[j]);
      for (unsigned k = 0; k < 2; k++)
        x = detail::process(page.effects[k], p.insert[k], x, p.amount[k]);
      int amp = (int(x) * int(page.tail) * int(volume[page.slot])) >> 14;
      left += (amp * int(127 - p.pan)) >> 7;
      right += (amp * int(p.pan)) >> 7;
      if (!fed[j] && !--page.tail) {
        page.effects[0] = {};
        page.effects[1] = {};
        if (!page.current)
          page.slot = 0;
      }
    }
    ++now;
    return {clip(left), clip(right)};
  }
  // Interleaved signed PCM16. Split at ordered events, including same-frame edits.
  void render(Sample *lr, unsigned frames) {
    while (frames--) {
      auto y = tick();
      *lr++ = y.left;
      *lr++ = y.right;
    }
  }

private:
  static Sample clip(int x) { return Sample(std::clamp(x, -32768, 32767)); }
};
} // namespace mm159
