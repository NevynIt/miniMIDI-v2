#pragma once
#include "grooves.hpp"
#include "mini/sequencer.hpp"

// Night Train is an arrangement of the stock After Hours score. The Studio shell
// owns the player, Patchbay, transport commands and release of the previous preset.
namespace studio {
class Train {
  static constexpr mini::Id cue = 0xf0000071u;
  mini::Tick nextBar = 0;
  bool conducting = false;
  unsigned char current = 0;

  void arrange(mini::Sequencer &seq) {
    using namespace mini;
    const auto t = seq.transport();
    if (!t.playing || t.position < nextBar) return;
    const auto n = t.position / bar;
    current = n % 16;
    // The reduced player has room for exactly one full scene. Intervals are
    // half open. At an exact downbeat the previous cue can still be due at
    // frame zero of the next advance. Let it land before booking the next one.
    if (seq.pending()) return;
    nextBar = (n + 1) * bar;
    const unsigned next = (current + 1) % 16;
    constexpr int changes[] = {0, -1, 0, -1, 1, -1, -1, 2, 0, -1, 1, -1, 0, -1, 1, 2};
    const int scene = changes[next];
    if (scene < 0) return;
    if (next != 0 && next != 8) {
      seq.request({Op::Scene, {0, scene}, When::NextBar, 0, {}, cue});
      return;
    }
    // Leave the user's three stored scenes alone. Bars 1 and 9 are subsets of A.
    for (int tr = 0; tr < tracks; ++tr) {
      const bool rest = next == 0 ? introRest(tr) : (tr < 4 || tr == 7);
      seq.request({rest ? Op::StopTrack : Op::Launch, {tr, 0}, When::NextBar, 0, {}, cue});
    }
  }
  static constexpr bool introRest(int tr) { return tr == 1 || tr == 3 || tr == 6 || tr == 7; }

public:
  void start(mini::Sequencer &seq) {
    static_assert(mini::tracks == 8 && mini::slots >= 3 && mini::maxRequests >= mini::tracks);
    mini::demo::load(seq, 1);
    resume(seq);
  }
  void resume(mini::Sequencer &seq) {
    for (int tr = 0; tr < mini::tracks; ++tr)
      if (introRest(tr)) seq.request({mini::Op::StopTrack, {tr, 0}});
    current = 0;
    nextBar = mini::bar;
    conducting = true;
    seq.play();
  }
  void tick(mini::Sequencer &seq, unsigned ms) {
    if (!conducting) {
      seq.advance(mini::Frame(ms) * 48);
      return;
    }
    // Usually one ms. Bound catch-up chunks well below the fastest possible bar.
    while (ms) {
      const unsigned slice = ms > 100 ? 100 : ms;
      seq.advance(slice * 48);
      arrange(seq);
      ms -= slice;
    }
  }
  void lead(mini::Sequencer &seq) {
    if (conducting && seq.pending()) seq.cancel(cue);
    conducting = false;
  }
  bool automatic() const { return conducting; }
  unsigned section() const { return current; } // zero-based bar, meaningful while automatic
};
} // namespace studio
