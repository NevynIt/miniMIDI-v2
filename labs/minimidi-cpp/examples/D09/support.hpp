#pragma once
#include <minimidi/interaction.hpp>
#include <minimidi/scripting.hpp>

namespace cue {
using namespace minimidi;
using namespace minimidi::scripting;
namespace ui = interaction;
using Beat = ui::Value<struct Position, 1, 4>;
using Changes = ui::Edits<Beat, int, 1>;
inline bool apply(Beat &beat, const int &requested) noexcept {
  return beat.set(requested);
}

// Render one synthetic diagnostic block, with the selected beat accented.
struct Click {
  Beat applied{};
  Pcm output{};
  Result block(Block b) noexcept {
    output = {};
    output.sample[0] = (int((b / 750) % 4) + 1 == applied.get()) ? 8192 : 1024;
    return Result::ok;
  }
};

// One outstanding command on a dedicated domain in one attachment epoch.
struct Mail {
  int request = 0;
  int reply = 0;
  bool waiting = false;
  bool accept(const ui::Receipt &r, Session session, unsigned seq,
              const Changes &state) noexcept {
    if (!waiting || r.source.id != session.id ||
        r.source.generation != session.generation || r.sequence != seq ||
        r.revision != state.revision())
      return false;
    reply =
        (r.result == ui::Result::applied || r.result == ui::Result::unchanged)
            ? state.read().get()
            : -1;
    waiting = false;
    return true;
  }
};

// Synthetic clock observations for Task admission only. No Lua execution.
struct Expiry {
  Cycles elapsed = 0;
  unsigned position = 0;
  Phase resume(Cycles allowance) noexcept {
    if (allowance < 100)
      return Phase::failed;
    while (position < 7 && elapsed + 100 <= allowance) {
      elapsed += 100;
      ++position;
    }
    return position == 7 ? Phase::done : Phase::ready;
  }
};

template <class P>
bool prepare(Task<P> &job, calls::Bound<&Task<P>::rr> cost, Cycles reserve,
             Cycles slot) noexcept {
  return cost.fits(11, calls::Path::service, 1, slot) &&
         job.arm(cost, 11, reserve);
}
} // namespace cue
