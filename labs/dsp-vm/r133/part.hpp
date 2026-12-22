#pragma once
#include "player.hpp"
namespace tour {
using namespace atlas;
struct Music {
  Player p{};
  unsigned hash = 2166136261u, peak = 0, clip = 0, gap = 0, late = 0,
           attacks = 0, wrong = 0;
  unsigned first = 0, returned = 0,
           owners = 0;
  static constexpr unsigned chord[] = {62, 65, 69, 72, 76, 79, 82, 86};
  // An attack is due 70 ms after each browse. No lookup can stall this
  // timeline.
  static unsigned selection(unsigned k, unsigned step) {
    if (k == 0 || k == 800 || k == 2000 + 126 * step)
      return 0;
    if (k == 400 || k == 900)
      return 127;
    if (k >= 2000 && k < 2000 + 126 * step && (k - 2000) % step == 0)
      return 1 + (k - 2000) / step;
    return None;
  }
  void audio(unsigned k, unsigned step, unsigned voices,
             bool fallback = false) {
    int32_t sum[Frames]{};
    auto &b = p.bank;
    unsigned n = 0;
    auto at = [&](unsigned offset) {
      if (n != offset)
        p.render(sum + n, offset - n);
      n = offset;
    };
    auto note = [&](unsigned pitch, unsigned v, unsigned want) {
      if (v) {
        late += b.program(b.current) != (fallback ? None : want);
        ++attacks;
      }
      if (!p.note(pitch, v))
        ++wrong;
    };
    if (k == 200 || k == 1000) {
      at(28);
      for (unsigned i = 0; i < voices; i++)
        note(chord[i], k == 200 ? 87 : 0, 0);
    }
    if (k == 470 || k == 1180) {
      at(7);
      for (unsigned i = 0; i < 2; i++)
        note(74 + 3 * i, k == 470 ? 82 : 0, 127);
    }
    if (k == 700) {
      for (unsigned i = 0; i < voices + 2; i++) {
        auto &v = p.v[i];
        if (v.live && v.down &&
            b.program(v.slot) == (fallback ? None : (i < voices ? 0u : 127u)))
          ++owners;
      }
    }
    // An extra attack verifies continued play during simulated media loss.
    if (k == 1300 || k == 1500) {
      at(19);
      note(56, k == 1300 ? 78 : 0, 127);
    }
    if (step >= 100 && k >= 2000 && k < 2000 + 127 * step) {
      const unsigned delta = (k - 2000) % step, i = (k - 2000) / step;
      if (delta == 70 || delta == 95) {
        at(13);
        note(48 + (i * 7) % 29, delta == 70 ? 71 : 0, i == 126 ? 0 : i + 1);
      }
    }
    if (k == 2000 + 127 * step + 200 || k == 2000 + 127 * step + 500) {
      at(28);
      note(62, k == 2000 + 127 * step + 200 ? 87 : 0, 0);
    }
    at(Frames);
    bool silent = true;
    for (unsigned j = 0; j < Frames; ++j) {
      int x = sum[j];
#ifdef CAPTURE_ATLAS
      CAPTURE_ATLAS(k,j,x);
#endif
      if (x < -32768 || x > 32767)
        ++clip;
      if (unsigned(x < 0 ? -x : x) > peak)
        peak = unsigned(x < 0 ? -x : x);
      hash = (hash ^ uint16_t(x)) * 16777619u;
      silent &= x == 0;
      if (x && !first) {
        first = k * Frames + j;
      }
      if (x && !returned && k >= 2000 + 127 * step + 200)
        returned = k * Frames + j;
    }
    if (k >= 201 && k < 1180 && silent)
      ++gap;
  }
};
} // namespace tour
