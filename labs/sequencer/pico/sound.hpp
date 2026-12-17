#pragma once
#include "kit.hpp"
#include "mini/sequencer.hpp"
#include "studio.hpp"
#include <type_traits>

// The Keys renderer is the Fixed16 DSP-VM specialization from USB Descriptors.
// Only the demo wiring, percussion levels and stereo output are specific to this score.
namespace train {
static_assert(std::is_same_v<dsp::Sample, int16_t> && DSP_PHASE_BITS == 32);
struct Stereo {
  int16_t left, right;
};
static_assert(sizeof(Stereo) == 4);
struct Sound {
  mm::Keys keys;
  band::Kit kit;
  int16_t space[2701]{};
  unsigned index = 0, filled = 0;
  void input(unsigned tr, mini::Midi m) {
    if ((m.status & 240) == 176 && m.a == 123) {
      keys.reset();
      kit = {};
      filled = 0;
    } else if (tr < 4 && m.on())
      kit.hit(m.a, m.b);
    else if (tr >= 4)
      keys.midi(m.status, m.a, m.b, tr + 1);
  }
  void render(Stereo (&output)[64]) {
    int16_t pitched[64];
    keys.render(pitched);
    for (int i = 0; i < 64; i++) {
      const int drums = kit.sample();
      const int direct = pitched[i];
      const int wet = filled == 2701 ? space[index] : 0;
      space[index] = dsp::saturate(direct + wet / 4);
      if (++index == 2701) index = 0;
      if (filled < 2701) ++filled;
      const int sum = (direct * 6 + drums * 3) / 8;
      output[i] = {dsp::saturate(sum + wet / 12), dsp::saturate(sum + wet / 4)};
    }
  }
};
} // namespace train
