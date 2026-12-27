#include "examples/dummy.h"
#include <assert.h>
int main(void) {
#if defined(PB)
  const fw_midi m[] = {{144, 60, 101}, {176, 1, 103}};
  fw_block b = {{0, 48000, 32}, m, 2};
  assert(dummy_pb(0, &b) == 96438309u);
#elif defined(RR)
  dummy_state s = {1};
  fw_clock c = {0, 48000, 32};
  assert(!dummy_rr(&s, &c) && !s.pending);
  c.first += 32;
  assert(!dummy_rr(&s, &c));
#elif defined(CALL)
  assert(dummy_call(0, 96438309u) == 96439706u);
#else
#error Select exactly one example
#endif
}
