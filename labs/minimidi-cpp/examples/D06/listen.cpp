#include "support.hpp"
using namespace cliplog;

namespace {
float loop[96000];
unsigned outcomeCode;

// A two-block preparation window for a harmony change at block 1500.
// The service step cannot retroactively change an attack.
struct Phrase {
  Cycles elapsed = 0;
  unsigned slowBlocks;
  bool armed = false;
  bool harmony = false;
  Result prepareChord(Block b) noexcept {
    elapsed += 400;
    if (b < 1498 || b >= 1500 || armed)
      return Result::idle;
    armed = true;
    return Result::ok;
  }
};
int triangle(unsigned phase) {
  int i = phase & 1023;
  return i < 256 ? i : i < 768 ? 512 - i : i - 1024;
}
Result play(Phrase &p, Block block) noexcept {
  constexpr unsigned steps[] = {5, 6, 8, 6};
  unsigned b = unsigned(block);
  if (b == 1500)
    p.harmony = p.armed;
  for (unsigned i = 0; i < 32; ++i) {
    unsigned f = (b % 750) * 32 + i;
    unsigned phase = f * steps[b / 750];
    int sample = triangle(phase) * 22;
    if (p.harmony)
      sample += triangle(phase * 3 / 2) * 18;
    float attack = f < 192 ? f / 192.f : 1.f;
    float fade = (23999 - f) / 24000.f;
    loop[b * 32 + i] = sample * (attack * fade * fade / 32768.f);
  }
  // Inject elapsed observations. No host instruction timing is implied.
  p.elapsed += (b >= 1498 && b < 1498 + p.slowBlocks) ? 12001 : 9000;
  return Result::ok;
}
} // namespace
extern "C" unsigned outcome() { return outcomeCode; }
extern "C" float *render(unsigned mode) {
  if (mode > 2)
    return nullptr;
  Phrase phrase{0, mode};
  const Entry pb[] = {Entry::bind<&play>(phrase, 12000)};
  const Entry rr[] = {Entry::bind<&Phrase::prepareChord>(phrase, 1000)};
  const Plan plans[] = {{150000000, 48000, 12000, 1000, 14000, 6000, pb, rr}};
  Core core[1];
  if (!Core::prepare(core, plans))
    return nullptr;
  Cadence cue(1499, 2);
  unsigned deferred = 0;
  for (Block b = 0; b < 3000; ++b) {
    phrase.elapsed = 100;
    auto r =
        core[0].tick(b, [&]() noexcept -> Cycles { return phrase.elapsed; });
    if (!r.accepted || r.failed || r.late || r.rrOver)
      return nullptr;
    deferred += r.deferred;
    if (b == 1498 || b == 1499) {
      bool lost = cue.missed(b, r.turn == rr && r.rr == Result::ok);
      if (b == 1499)
        outcomeCode = lost ? 2 : unsigned(deferred != 0);
    }
  }
  return loop;
}
