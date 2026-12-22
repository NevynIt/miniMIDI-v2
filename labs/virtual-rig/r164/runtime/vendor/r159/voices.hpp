// R148 voices.hpp. Local namespace, optional empty boot and bounded reconfiguration.
// Audio and release pairing use the original merged destination FIFO.
#pragma once
#include <array>
#include <cstdint>

namespace mm159 {
enum class Result { ok, invalid, disable_another, insufficient_voices };
enum class Mode { single, multi };

template <unsigned N> class Bank {
  static_assert(N > 0 && N <= 65535);

public:
  struct Slot {
    unsigned bytes = 0, minimum = 0, limit = N;
    bool drums = false;
  };
  struct Voice {
    unsigned slot = 0, key = 0, velocity = 0, position = 0;
    std::uint64_t id = 0, release = 0;
  };
  using Layout = std::array<Slot, 16>;
  static Layout factory(unsigned bytes) {
    Layout a{};
    for (auto &s : a)
      s.bytes = bytes;
    a[9].drums = true;
    return a;
  }

private:
  Layout layout;
  unsigned budget;
  Mode mode = Mode::multi;
  bool enabled[17]{}, sustain[17]{};
  std::uint16_t pending[17][128]{};
  std::array<Voice, N> pool{};
  std::uint64_t tick = 0;

  static bool earlier(const Voice &a, const Voice &b) {
    if (bool(a.release) != bool(b.release))
      return a.release != 0;
    return a.release ? a.release < b.release : a.id < b.id;
  }

public:
  Bank(Layout config, unsigned bytes, bool start = true) : layout(config), budget(bytes) {
    if (start)
      load(1);
  }
  Result configure(unsigned s, unsigned minimum, unsigned limit) {
    if (!s || s > 16 || !limit || minimum > limit || limit > N)
      return Result::invalid;
    unsigned active = 0, reserved = 0;
    for (auto &v : pool)
      active += v.slot == s;
    for (unsigned i = 1; i <= 16; ++i)
      if (loaded(i))
        reserved += i == s ? minimum : layout[i - 1].minimum;
    if (active > limit || reserved > N)
      return Result::insufficient_voices;
    layout[s - 1].minimum = minimum;
    layout[s - 1].limit = limit;
    return Result::ok;
  }
  const Layout &assignments() const { return layout; }
  const auto &voices() const { return pool; }
  bool loaded(unsigned s) const { return s && s <= 16 && enabled[s]; }
  void disable(unsigned s) {
    if (!loaded(s))
      return;
    enabled[s] = sustain[s] = false;
    for (auto &v : pool)
      if (v.slot == s)
        v = {};
  }
  Result select(unsigned s, Mode next) {
    if (!s || s > 16)
      return Result::invalid;
    unsigned memory = budget, remaining = N;
    for (unsigned i = 1; i <= 16; ++i) {
      if (i != s && (next == Mode::single || !enabled[i]))
        continue;
      const auto &cfg = layout[i - 1];
      if (!cfg.limit || cfg.minimum > cfg.limit || cfg.limit > N)
        return Result::invalid;
      if (cfg.bytes > memory)
        return Result::disable_another;
      if (cfg.minimum > remaining)
        return Result::insufficient_voices;
      memory -= cfg.bytes;
      remaining -= cfg.minimum;
    }
    if (next == Mode::single)
      for (unsigned i = 1; i <= 16; ++i)
        if (i != s)
          disable(i);
    enabled[s] = true;
    mode = next;
    return Result::ok;
  }
  Result load(unsigned s) { return select(s, mode); }

  // One FIFO per destination and pitch. Silent attacks also consume releases.
  std::uint64_t on(unsigned s, unsigned key, unsigned velocity = 100) {
    if (!s || s > 16 || key > 127 || velocity > 127)
      return 0;
    if (!velocity) {
      off(s, key);
      return 0;
    }
    auto &queue = pending[s][key];
    if (queue == UINT16_MAX)
      return 0; // latched until panic
    ++queue;
    if (!loaded(s) || queue == UINT16_MAX)
      return 0;
    unsigned count[17]{};
    for (auto &v : pool)
      ++count[v.slot];
    Voice *target = nullptr;
    bool capped = count[s] >= layout[s - 1].limit;
    for (auto &v : pool) {
      if (v.slot == s && count[s] < layout[s - 1].minimum)
        continue;
      if (v.slot != s) {
        if (capped)
          continue;
        if (!v.slot) {
          target = &v;
          break;
        }
        if (count[v.slot] <= layout[v.slot - 1].minimum)
          continue;
      }
      if (!target || earlier(v, *target))
        target = &v;
    }
    if (!target)
      return 0;
    *target = {s, key, velocity, queue, ++tick, 0};
    return tick;
  }
  void off(unsigned s, unsigned key) {
    if (!s || s > 16 || key > 127)
      return;
    auto &q = pending[s][key];
    if (!q || q == UINT16_MAX)
      return;
    --q;
    for (auto &v : pool)
      if (v.slot == s && v.key == key && v.position && !--v.position && !sustain[s])
        v.release = ++tick;
  }
  void pedal(unsigned s, bool down) {
    if (!loaded(s))
      return;
    sustain[s] = down;
    if (!down)
      for (auto &v : pool)
        if (v.slot == s && !v.position && !v.release)
          v.release = ++tick;
  }
  // Explicit destination reset only. Ordinary merged note-offs still run FIFO.
  void releaseSlot(unsigned s, bool cut) {
    if (!s || s > 16)
      return;
    for (auto &q : pending[s])
      q = 0;
    sustain[s] = false;
    for (auto &v : pool)
      if (v.slot == s) {
        if (cut)
          v = {};
        else if (!v.release) {
          v.position = 0;
          v.release = ++tick;
        }
      }
  }
  void finish(std::uint64_t id) {
    for (auto &v : pool)
      if (v.id == id)
        v = {};
  }
  void panic() {
    pool = {};
    for (auto &row : pending)
      for (auto &q : row)
        q = 0;
    for (auto &p : sustain)
      p = false;
  }
};
} // namespace mm159
