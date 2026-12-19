#pragma once
#include "wire.hpp"
#include <algorithm>
namespace recovery {
using namespace mm;
constexpr unsigned Ring = 8, Hop = 3, Cut = 1400, Grant = 1620, Return = 1632,
                   Wet = 1725;
constexpr unsigned Begin = 600, End = 2700;
constexpr unsigned Epoch =
    24; // unused channel-zero rows, covered by Wire::check
struct Node {
  Board board, lost;
  Track<14> history;
  Synth synth;
  Block out;
  unsigned misses = 0, first = 0, resumed = 0, restored = 0, attacks = 0,
           releases = 0, held = 0;
  bool assigned = false, ready = false;
  void command(unsigned k, Wire &tx) {
    tx = {};
    tx.midi(schedule(k), k);
    if (k == Grant && lost != A) {
      tx.set(Epoch, 0, 2);
      tx.set(Epoch + 1, 0, lost);
      tx.set(Epoch + 2, 0, Return);
    }
    tx.seal(A, k, 2);
  }
  void prime(unsigned k, Wire &tx) {
    if (board == A)
      command(k, tx);
    else {
      tx = {};
      tx.set(Epoch, 0, 1);
      tx.seal(board, k, 2);
    }
  }
  bool muted(unsigned t) const {
    return board == lost && board != A && t >= Cut && (!assigned || t < Return);
  }
  void process(unsigned k, const Wire &x, const Wire &y, Wire &tx) {
    const unsigned t = k + Hop;
    if (board == A) {
      command(t, tx);
      const bool b = x.valid(B, k, 2) &&
                     x.get(Epoch, 0) == (lost == B && k >= Return ? 2 : 1);
      const bool c = y.valid(C, k, 2) &&
                     y.get(Epoch, 0) == (lost == C && k >= Return ? 2 : 1);
      const bool ok = lost == B ? b : c;
      if (!ok) {
        if (!misses++)
          first = k;
        ready = false;
      } else if (misses && k >= Return) {
        if (!resumed)
          resumed = k;
        ready = true;
      }
      history.advance(k + 1);
      if (b)
        x.unpack(1, history.at(k));
      if (c && (lost != C || k < Cut || (ready && k >= Wet))) {
        if (lost == C && k >= Wet && !restored)
          restored = k;
        y.unpack(1, out);
      } else
        std::memcpy(out, history.at(k - Hop), sizeof out);
      return;
    }
    const Wire &ctl = board == C ? x : y;
    if (board == lost && k == Grant && ctl.valid(A, k, 2) &&
        ctl.get(Epoch, 0) == 2 && ctl.get(Epoch + 1, 0) == board &&
        ctl.get(Epoch + 2, 0) == Return)
      assigned = true;
    tx = {};
    if (muted(t)) {
      if (t == Cut) {
        synth = {};
        held = 0;
      }
      // Flush old delay in small slices while the writer is disabled.
      for (unsigned n = 0; n < 4; n++)
        std::memset(history.at(4 * (t - Cut) + n), 0, sizeof(Block));
      return;
    }
    Receipt r;
    if (board == B) {
      Batch batch;
      if (ctl.valid(A, k, 2))
        ctl.decode(k, batch);
      r = synth.apply(k, batch);
      attacks += r.on;
      releases += r.off;
      held = r.held;
      synth.render(out);
    } else {
      history.advance(k + 1);
      if (y.valid(B, k, 2) &&
          y.get(Epoch, 0) == (lost == B && k >= Return ? 2 : 1))
        y.unpack(1, history.at(k));
      echo(history.at(k), history.at(k - Delay), out);
      tx.audio(2, history.at(k));
    }
    tx.audio(1, out);
    tx.set(Epoch, 0, assigned ? 2 : 1);
    tx.seal(board, t, 2, r);
  }
};
static_assert((Return - Cut) * 4 >= Track<14>::Depth);
} // namespace recovery
