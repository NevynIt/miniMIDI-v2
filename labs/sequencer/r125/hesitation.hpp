#pragma once
#include "../r106/rehearsal.hpp"
#include <array>

// Feed this array to the same Replay endpoint and clock as R106. A changed
// attack must be scheduled at its new frame, not sent from the old callback.
namespace r125 {
constexpr auto rehearsal(bool holdBack, bool earlyButtons = false) {
  std::array<r106::Gesture, r106::count> out{};
  unsigned used = 0;
  for (auto g : r106::events) {
    if (holdBack && g.frame == 30048 && g.status == 144 && g.a == 65) g.frame += 2400;
    // Chord variant only. Moving the two Clip Stops half a beat earlier
    // leaves Halo's scene stable from the poll until the bar-five cut.
    if (earlyButtons && g.cable == 1 && g.frame >= 336000 && g.frame <= 342048) g.frame -= 12000;
    unsigned i = used++;
    while (i && out[i - 1].frame > g.frame) {
      out[i] = out[i - 1];
      --i;
    }
    out[i] = g;
  }
  return out;
}
inline constexpr auto hesitation = rehearsal(true);
static_assert(hesitation[12].frame == 32448 && hesitation[13].frame == 36048);
} // namespace r125
