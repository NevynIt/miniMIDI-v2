#include "support.hpp"
using namespace splice;

static float audio[96000];
static Decision third;

extern "C" int outcome() { return int(third); }

// Render offline. Simulate owner turns with explicit block numbers.
// Mode 0 delivers beat three, 1 selects silence, 2 misses by one block.
extern "C" float *render(unsigned mode) {
  if (mode > 2)
    return nullptr;
  Pcm wave{};
  for (int i = 0; i < 32; ++i)
    wave.sample[i] = 1100 * (i < 8 ? i : i < 24 ? 16 - i : i - 32);
  Library library{{&wave, nullptr}};
  Routes q;
  Level level;
  if (level.set(65) != Status::ok)
    return nullptr;
  constexpr unsigned step[] = {48, 60, 72, 60};
  for (unsigned beat = 0; beat < 4; ++beat) {
    const bool late = beat == 2 && mode == 2;
    const Block due = 750 * (beat + 1);
    Routes::Ticket t, echo;
    Route r{};
    if (q.submit({unsigned(beat == 2 && mode == 1), due}, t) !=
            Status::accepted ||
        q.start(r, echo) != Status::ok)
      return nullptr;
    const Pcm *found = nullptr;
    const Pcm *selected = nullptr;
    if (late && collect(q, t, due, selected) != Decision::waiting)
      return nullptr;
    if (library.lookup(r.slot, found) != Status::ok ||
        q.finish(echo, {found, r.due}) != Status::ok)
      return nullptr;
    auto result = collect(q, t, due + late, selected);
    if (result == Decision::error || result == Decision::waiting)
      return nullptr;
    if (beat == 2)
      third = result;
    Preview table{};
    if (selected && convert(*selected, level, 32, table) != Status::ok)
      return nullptr;
    for (unsigned f = 0; f < 24000; ++f) {
      const float attack = f < 192 ? f / 192.f : 1.f;
      const float decay = (23999 - f) / 24000.f;
      audio[beat * 24000 + f] =
          table.frames[((f * step[beat]) >> 8) & 31] * attack * decay * decay;
    }
  }
  return audio;
}
