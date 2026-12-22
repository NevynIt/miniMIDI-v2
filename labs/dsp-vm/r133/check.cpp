#include <initializer_list>
// Independent host take. Dispatch the fixed source functions, with
// instantaneous selections and no media, cache, transfers, relocation or native
// Arm calls.
#include "part.hpp"
#include <cassert>
#include <cstdio>
namespace r35 {
alignas(1024) uint8_t arena[Pages * Page];
}
using namespace tour;
int main(int argc, char **) {
  // stdin is either empty (ideal) or the measured list of commit tick and ID.
  unsigned table[16000], tick, id;
  for (auto &x : table)
    x = None;
  bool replay = argc == 2;
  unsigned pick = 0, spacing = 0, residentOnly = 0;
  if (replay) {
    assert(scanf("%u%u%u", &pick, &spacing, &residentOnly) == 3);
    while (scanf("%u%u", &tick, &id) == 2) {
      assert(tick < 16000 && id < 128);
      table[tick] = id;
    }
  }
  for (unsigned n = 1; n <= 6; n++) {
    for (unsigned step : {1u, 10u, 100u})
      for (bool resident : {false, true}) {
        if (replay &&
            (n != pick || spacing != step || residentOnly != resident))
          continue;
        Music s;
        auto &p = s.p;
        auto &b = p.bank;
        auto end = step == 100 ? 16000u : step == 1 ? 3000u : 4200u;
        for (unsigned k = 0; k < end; k++) {
          p.retire();
          auto id = replay ? table[k] : Music::selection(k, step);
          if (id != None && !resident) {
            unsigned j = 0;
            while (b.slots[j].voices)
              ++j;
            b.current = j;
            b.slots[j].object = id + 2;
          }
          s.audio(k, step, n, resident);
        }
        assert(s.owners == n + 2 && !s.wrong && (replay || !s.late) && !s.gap &&
               !s.clip && !p.drops);
        for (auto &v : p.v)
          assert(!v.live);
        printf("resident=%d step=%u n=%u hash=%08x first=%u back=%u peak=%u "
               "voices=%u notes=%u late=%u\n",
               resident, step, n, s.hash, s.first, s.returned, s.peak, p.peak,
               s.attacks, s.late);
      }
  }
}
