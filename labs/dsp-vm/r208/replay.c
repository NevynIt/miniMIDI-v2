#include "fixture.h"
#include "numeric208.h"
#include <assert.h>
#include <stdio.h>
extern int osc208(uint32_t);
static uint32_t pb(void *s, const fw_block *b) {
  uint32_t *p = s, hash = 0;
  for (unsigned i = 0; i < b->clock.frames; i++) {
    hash = hash * 33u + (uint16_t)mm208_mul(osc208(*p), -16384);
    *p += 0x201ffffu;
  }
  return hash;
}
static uint32_t rr(void *s, const fw_clock *c) {
  (void)c;
  return *(uint32_t *)s;
}
static uint32_t call(void *s, uint32_t a) {
  (void)s;
  return mm208_sat(mm208_signed(a));
}
int main(void) {
  fw_fixture f = {.version = 1, .rate = 48000, .blocks = 4};
  fw_entries entries = {1, pb, rr, call};
  fw_row rows[4];
  uint32_t phase = 0xff000000u;
  assert(fw_run(&entries, &phase, &f, rows) == FW_OK);
  for (int i = 0; i < 4; i++)
    printf("%08x %08x %08x\n", rows[i].pb, rows[i].call, rows[i].rr);
}
