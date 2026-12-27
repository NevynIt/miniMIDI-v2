#include "loader.h"
#include "voice.hpp"
// R274 host bridge, including direct mode for the second installation.
static Voice213 state;
extern "C" void reset_pulse() { init213(&state); }
extern "C" void end_pulse() { stop213(&state); }
extern "C" int render_pulse(instance236 *x, const fw_block *b, int32_t *out) {
  auto p = x->plan;
  if (x->phase != LIVE236 || pulse213(&state, b) != 32)
    return -1;
  unsigned addr = p->section[7].address;
  if (p->context)
    __builtin_memcpy(&addr, x->ram + (p->section[9].address - p->base), 4);
  int dest = addr == p->section[7].address   ? 0
             : addr == p->section[8].address ? 1
                                             : -1;
  if (dest < 0)
    return -1;
  auto port = x->ram + (addr - p->base);
  for (int i = 0; i < 32; i++) {
    __builtin_memcpy(port + 4 * i, state.pcm + i, 4);
    __builtin_memcpy(out + i, port + 4 * i, 4);
  }
  return dest;
}
