#pragma once
#include "adapter.hpp"
#include <algorithm>

namespace r135 {
enum class Phase : u8 { Free, Filling, Offered, Current, Ringing };
struct Slot {
  std::atomic<Phase> phase{Phase::Free};
  u32 generation = 0;
  Program program;
};
struct Voice {
  u32 pos = 0, step = 0;
  u8 slot = 0, zone = 0, src = 0, key = 0, velocity = 0;
  bool down = false;
  unsigned release = 0, fade = 0;
};
struct Sound {
  Mail mail;
  Slot slots[2]{};
  std::atomic<unsigned> selected{}; // 0 factory, 1..2 preloaded slots
  Voice voices[8]{};
  unsigned mask = 0, current = 0, strikes = 0, unassigned = 0, refused = 0, rejected = 0;
  unsigned changes = 0, bank = 0;
  void choose(unsigned s) {
    if (current == s)
      return;
    if (current)
      slots[current - 1].phase.store(Phase::Ringing);
    current = s;
    if (s)
      slots[s - 1].phase.store(Phase::Current);
    selected.store(s, std::memory_order_release);
    ++changes;
  }
  void gesture(Key key, int value = 0) {
    mail.post(key, value);
    if (key == Key::Builtin)
      choose(0);
  }
  // Core 1, exactly once before each rendered block, after draining MIDI.
  void latch(bool panic) {
    for (unsigned i = 0; i < 2; ++i) {
      auto &s = slots[i];
      auto phase = s.phase.load(std::memory_order_acquire);
      if (phase == Phase::Offered) {
        if (!panic && s.generation == mail.generation.load()) {
          choose(i + 1);
          continue;
        }
        ++rejected;
        s.phase.store(Phase::Free, std::memory_order_release);
      } else if (phase == Phase::Ringing) {
        bool used = false;
        for (unsigned b = mask; b; b &= b - 1)
          used |= voices[__builtin_ctz(b)].slot == i;
        if (!used)
          s.phase.store(Phase::Free, std::memory_order_release);
      }
    }
  }
  void silence() { mask = 0; }
  void detach(unsigned src) {
    for (unsigned b = mask; b; b &= b - 1) {
      unsigned i = __builtin_ctz(b);
      if (voices[i].src == src)
        mask &= ~(1u << i);
    }
  }
  static u32 speed(const Zone &z, int n) {
    // Q16 source frames per 48 kHz frame. Positive division for low keys.
    constexpr u32 pitch[] = {65536, 69433, 73562,  77936,  82570,  87480,
                             92682, 98193, 104032, 110218, 116772, 123715};
    unsigned k = unsigned(std::clamp(n - int(z.root) + z.semitones, -96, 96) + 96);
    return std::max<u32>(1u,
                         u32((uint64_t(z.rate) * pitch[k % 12] << (k / 12)) / (48000u * 256u)));
  }
  // The keyboard part alone uses these zones. The band and editor audition
  // stay independent. A new strike never steals a held note from an old set.
  bool attack(unsigned src, u8 n, u8 vel) {
    if (!current)
      return false;
    auto &p = slots[current - 1].program;
    bool matched = false;
    for (unsigned z = 0; z < p.count; ++z) {
      auto &r = p.zone[z];
      if (n < r.lo || n > r.hi || vel < r.low || vel > r.high)
        continue;
      matched = true;
      if (mask == 255) {
        ++refused;
        break;
      }
      unsigned i = __builtin_ctz(~mask);
      auto &v = voices[i];
      v = {0, speed(r, n), u8(current - 1), u8(z), u8(src), n, vel, true};
      mask |= 1u << i;
      ++strikes;
    }
    if (!matched)
      ++unassigned;
    return true;
  }
  // A retrigger under the pedal owns its own release. Pedal-up releases
  // only voices that already received an Off, even after changing programs.
  void off(unsigned src, int key, bool pedal) {
    for (unsigned b = mask; b; b &= b - 1) {
      auto &v = voices[__builtin_ctz(b)];
      if (v.src != src || v.release || (key < 0 ? v.down : v.key != key))
        continue;
      v.down = false;
      if (!pedal) {
        auto &z = slots[v.slot].program.zone[v.zone];
        v.release = 65536;
        v.fade = 65536 / std::max(1u, z.releaseMs * 48u) + 1;
      }
    }
  }
  int mix() {
    int sum = 0;
    for (unsigned b = mask; b; b &= b - 1) {
      unsigned i = __builtin_ctz(b);
      auto &v = voices[i];
      auto &p = slots[v.slot].program;
      auto &z = p.zone[v.zone];
      unsigned at = v.pos >> 16;
      auto *a = p.pcm + z.offset + at;
      int f = (v.pos >> 8) & 255;
      int pcm = (a[0] * (256 - f) + (at + 1 < z.frames ? a[1] : 0) * f) / 256;
      int x = (pcm * v.velocity / 128) * int(z.gain) / 4096;
      v.pos += v.step;
      if (v.release) {
        x = x * int(v.release >> 8) / 256;
        v.release -= std::min(v.release, v.fade);
      }
      sum += x;
      if ((v.pos >> 16) >= z.frames || (v.fade && !v.release))
        mask &= ~(1u << i);
    }
    return sum / 2;
  }
  unsigned count() const { return __builtin_popcount(mask); }
};
} // namespace r135
