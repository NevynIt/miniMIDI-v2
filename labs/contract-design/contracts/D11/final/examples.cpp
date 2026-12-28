#include "identity.hpp"
#include "support.hpp"
#include <cassert>
#include <cstdio>
using namespace countin;
extern "C" void tone(unsigned *, unsigned, const std::int16_t *,
                     std::int16_t *);
extern "C" void sum_pair(const std::int16_t *, const std::int16_t *,
                         std::int16_t *);
extern "C" unsigned tactile(unsigned);

void replay() {
  std::int16_t wave[32]{}, left[32], right[32], mix[32];
  for (unsigned i = 0; i < 32; ++i)
    wave[i] = i < 16 ? 2048 : -2048;
  unsigned a = 0, b = 0;
  tone(&a, 128, wave, left);
  tone(&b, 256, wave, right);
  sum_pair(left, right, mix);
  assert(a == 4096 && !b && mix[0] == 2048 && mix[31] == 0);
  assert(tactile(0) == 2 && tactile(1) == 1);
}

int main() {
  constexpr Project valid{Board::expanded, 2, 24, 104, false};
  const Evidence record{trusted, Grade::replay};
  // Distinct handles for every edited projection. A rejected edit never
  // replaces live.
  auto conflict = valid;
  conflict.board = Board::compact;
  auto edited = selected;
  edited.profile = 2;
  auto r = inspect(conflict, edited, record);
  assert(r.issue == Issue::overlap && r.row == 10 && r.other == 9);
  conflict.cuePin = 3;
  edited.profile = 3;
  r = inspect(conflict, edited, record);
  assert(r.issue == Issue::block && r.row == 2);
  auto overload = valid;
  overload.attacks = 25;
  edited.profile = 4;
  r = inspect(overload, edited, record);
  assert(r.issue == Issue::workload && r.row == 0 && r.other == 1);
  auto slow = valid;
  slow.leadFrames = 103;
  edited.profile = 5;
  r = inspect(slow, edited, record);
  assert(r.issue == Issue::lead && r.other == 3);
  auto external = valid;
  external.externalTable = true;
  edited.profile = 6;
  r = inspect(external, edited, record);
  assert(r.issue == Issue::memory && r.row == 0 && r.other == 11);
  auto changed = valid;
  changed.attacks = 20;
  edited.profile = 7;
  assert(inspect(changed, edited, record).issue == Issue::stale);
  auto duo = valid;
  duo.secondCue = true;
  edited.profile = 8;
  assert(inspect(duo, edited, record).issue == Issue::lead);
  duo.leadFrames = 136;
  edited.profile = 9;
  assert(inspect(duo, edited, record).issue == Issue::stale);
  auto pairProof = trusted;
  pairProof.profile = 9;
  assert(inspect(duo, edited, {pairProof, Grade::replay}).issue == Issue::none);
  auto corrupt = selected;
  corrupt.image[31] ^= 1;
  assert(inspect(valid, corrupt, record).issue == Issue::stale);
  assert(inspect(valid, selected, {trusted, Grade::unsupported}).issue ==
         Issue::unsupported);
  r = inspect(valid, selected, record);
  assert(r.issue == Issue::none && r.grade == Grade::replay);
  replay();
  std::printf("replay only: voices=2 events=51 lead=104 build=%zu report=%zu\n",
              sizeof(Build), sizeof(Report));
}
