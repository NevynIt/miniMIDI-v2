#include "cases.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct {
  uint64_t first;
  unsigned calls;
} spy;
static uint32_t pb(void *p, const fw_block *b) {
  spy *s = p;
  assert(s->calls % 3 == 0);
  assert(b->clock.first == s->first && b->clock.frames == 32);
  assert(b->count <= 4 && b->clock.rate == 44100);
  ++s->calls;
  return b->count;
}
static uint32_t call(void *p, uint32_t x) {
  spy *s = p;
  assert(s->calls % 3 == 1);
  ++s->calls;
  return x + 1;
}
static uint32_t rr(void *p, const fw_clock *c) {
  spy *s = p;
  assert(s->calls % 3 == 2 && c->first == s->first);
  s->first += 32;
  return ++s->calls;
}
static fw_entries e = {FW_VERSION, pb, rr, call};
static void reject(fw_fixture f, enum fw_result reason) {
  spy s = {0};
  fw_row rows[4], original[4];
  memset(rows, 0xa5, sizeof rows);
  memcpy(original, rows, sizeof rows);
  assert(fw_run(&e, &s, &f, rows) == reason);
  assert(!s.calls && !memcmp(original, rows, sizeof rows));
}
int main(void) {
  fw_row rows[4];
  fw_fixture f = cases[0];
  f.rate = 44100;
  f.first = UINT64_C(4294967264);
  for (unsigned i = 0; i < f.count; i++)
    f.input[i].frame += f.first;
  spy s = {f.first, 0};
  assert(fw_run(&e, &s, &f, rows) == FW_OK);
  assert(rows[1].clock.first == UINT64_C(4294967296));
  assert(rows[0].events[1] == 0x1fb00167 && rows[1].events[0] == 0x00b04a1c);
  assert(rows[2].pb == 0 && rows[2].call == 1 && rows[2].rr == 9);
  f.blocks = 4;
  f.count = 16;
  for (unsigned i = 0; i < 16; i++)
    f.input[i] = (fw_stimulus){f.first + i / 4 * 32, {144, 60, (uint8_t)i}};
  s = (spy){f.first, 0};
  assert(fw_run(&e, &s, &f, rows) == FW_OK && s.calls == 12);
  for (unsigned i = 0; i < 16; i++)
    assert(rows[i / 4].events[i % 4] == 0x903c00 + i);
  f.input[15].bytes.b = 128;
  reject(f, FW_DATA);
  reject(cases[5], FW_ORDER);
  reject(cases[6], FW_FULL);
  reject(cases[7], FW_RANGE);
  f = cases[0];
  f.first = 1;
  reject(f, FW_RANGE);
  f.first = UINT64_MAX - 31;
  f.count = 0;
  reject(f, FW_RANGE);
  f = cases[0];
  f.count = 17;
  reject(f, FW_FULL);
  f = cases[0];
  f.rate = 0;
  reject(f, FW_RANGE);
  f = cases[0];
  f.blocks = 0;
  reject(f, FW_RANGE);
  f.blocks = 5;
  reject(f, FW_RANGE);
  f = cases[0];
  f.version++;
  reject(f, FW_BAD_VERSION);
  e.version++;
  reject(cases[0], FW_BAD_VERSION);
  puts("PASS 44.1 kHz, 32-bit rollover, ordering, empty block, 4x4 cap, 12 "
       "atomic refusals");
}
