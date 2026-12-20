// Synthetic Switchback route. Output terminates in one 32-frame memory block.
#pragma once
#include "capture.hpp"
#include <initializer_list>
#include "../../audio-buffers/src/engine.hpp"
#include "../../dsp-vm/r05/control.hpp"

namespace inspect {
constexpr unsigned Rate = mm::Rate, Block = mm::Frames, Duration = mm::Slots * Block;
constexpr unsigned Hop = 1 + mm::DefaultLead;
static_assert(Rate == 48000 && Block == 32 && Hop == 3 && mm::Delay * Block == 12000);

struct Move {
  Frame frame;
  uint8_t cc, value;
};
inline constexpr Move moves[] = {{19550, 1, 103}, {20140, 74, 28},  {31461, 1, 66},   {32015, 74, 94},
                                 {67237, 1, 79},  {103225, 1, 100}, {103625, 74, 28}, {104080, 1, 36},
                                 {156011, 1, 55}, {175608, 1, 112}, {176390, 74, 48}, {177163, 1, 52},
                                 {180048, 1, 81}, {190003, 1, 64}};
inline constexpr Frame BurstStart = 175917;
inline constexpr unsigned BurstLength = 96;

struct Engine {
  mm::Rig rig;
  sweep::Hold target;
  sweep::Linear applied;
  unsigned nextMove, trim;
  bool flood;
  mm::Block sink;
  uint32_t checksum;

  void reset(unsigned gain, bool burst) {
    rig.reset(mm::DefaultLead);
    applied = {};
    target = {};
    nextMove = 0;
    trim = gain;
    flood = burst;
    checksum = 0;
  }
  static void batch(Take &take, Frame now, unsigned slot, Port port, const mm::Batch &b) {
    for (unsigned j = 0; j < b.count; ++j) {
      auto m = b.messages[j];
      take.record({now, slot * Block, port, uint8_t(j), m.status, m.key, m.velocity});
    }
  }
  void markers(Take &take, unsigned k) const {
    // Read the wire position just consumed. step() wrote three slots ahead.
    const auto i = k % mm::DmaSlots;
    mm::Batch score{};
    if (rig.wire[mm::A][i].decode(k, score) && score.count)
      batch(take, k * Block, k, Port::Score, score);
    // Expand receipt tags from the original synthetic batch. A receipt is
    // evidence of a batch, never a second MIDI message on the route.
    for (auto board : {mm::B, mm::C}) {
      auto receipt = rig.wire[board][i].receipt();
      if (receipt.stamp) {
        const unsigned source = receipt.stamp - 1;
        batch(take, k * Block, source, board == mm::B ? Port::SynthTag : Port::ReturnTag,
              mm::schedule(source));
      }
    }
    // A mathematical landmark, separate from the two receipt ports.
    if (k >= mm::Delay + 2 * Hop) {
      const auto source = k - mm::Delay - 2 * Hop;
      batch(take, k * Block, source, Port::Repeat, mm::schedule(source));
    }
  }
  void change(Move m, Take *take) {
    sweep::Write w{m.frame, 0, m.value, m.cc == 1 ? sweep::Knob : sweep::CC74};
    target.write(w);
    applied.write(w);
    if (take)
      take->record({m.frame, m.frame, Port::Control, 0, 0xb0, m.cc, m.value});
  }
  void step(Take *take) {
    const unsigned k = rig.slot;
    mm::CaptureBlock pcm;
    rig.step(pcm);
    if (take)
      markers(*take, k);
    // C produced this slot from k-Hop. Its ring still contains the delayed
    // term. Reconstruct the wide echo sum before mm::pcm clamped it.
    const auto *past = rig.nodes[mm::C].history.at(k - Hop - mm::Delay);
    for (unsigned i = 0; i < Block; ++i) {
      const Frame now = k * Block + i;
      if (nextMove < sizeof moves / sizeof *moves && moves[nextMove].frame == now)
        change(moves[nextMove++], take);
      if (flood && now - BurstStart < BurstLength)
        change({now, 74, uint8_t((now - BurstStart) * 47 % 128)}, take);
      const auto v = applied.tick();
      const auto &p = pcm[i];
      // Synthetic A right channel. 64-bit intermediate for the two scaled controls.
      const int raw = int(int64_t(p.wet) * trim * (10000 + 4 * v.colour) * (10000 + v.pan) / 200000000);
      sink[i] = mm::pcm(raw);
      checksum = checksum * 31u + uint16_t(sink[i]);
      if (take) {
        const int wide = p.bypass + (past[i] * 9) / 16;
        take->sample(now, {p.dry, p.bypass, p.wet, sink[i], wide, raw, target.current.colour, v.colour,
                           target.current.pan, v.pan});
      }
    }
  }
};
} // namespace inspect
