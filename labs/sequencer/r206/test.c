#include "clock.h"
#include "cases.h"
#include "examples/dummy.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>

static void trace(uint64_t epoch, uint64_t start, uint32_t rate, unsigned n) {
  frame_source s;
  frame_tick t;
  assert(frame_start(&s, epoch, start, rate));
  for (unsigned i = 0; i < n; ++i) {
    int ok = frame_next(&s, &t);
    printf("%" PRIu64 ",%" PRIu64 ",%" PRIu32 ",%u,%d,%" PRIu64 ",%" PRIu32 "\n",
           t.epoch, start, t.block.rate, i, ok, t.block.first, t.block.frames);
  }
}

int main(void) {
  const fw_entries entries = {FW_VERSION, dummy_pb, dummy_rr, dummy_call};
  frame_source s = {0};
  frame_tick t = {0};
  assert(!frame_next(&s, &t));
  for (unsigned i = 0; i < 5; i++) {
    dummy_state state = {0};
    fw_row rows[FW_BLOCK_CAP];
    assert(fw_run(&entries, &state, &cases[i], rows) == FW_OK);
    assert(frame_start(&s, 42, cases[i].first, cases[i].rate));
    for (unsigned k = 0; k < cases[i].blocks; k++) {
      assert(frame_next(&s, &t));
      assert(t.epoch == 42 && t.block.first == rows[k].clock.first &&
             t.block.rate == rows[k].clock.rate && t.block.frames == rows[k].clock.frames);
    }
  }
  assert(frame_start(&s, 0, 0, 48000));
  assert(!frame_start(&s, 55, 1, 44100));
  assert(!frame_start(&s, 56, 32, 0));
  assert(!frame_start(&s, 57, UINT64_MAX-31, 44100));
  assert(!frame_next(&s, NULL) && !frame_next(&s, &s.next));
  /* Cross a full 32-bit block index too, without waiting 33 days. */
  frame_source peer;
  const uint64_t base = (UINT64_C(1)<<37)-64;
  assert(frame_start(&peer, 99, base, 44100));
  for (uint64_t i = 0; i < (UINT64_C(1)<<27)+2; ++i) {
    assert(frame_next(&s, &t));
    assert(t.epoch == 0 && t.block.first == 32*i &&
           t.block.frames == 32 && t.block.rate == 48000);
    if (i < 4) {
      frame_tick u;
      assert(frame_next(&peer, &u));
      assert(u.epoch == 99 && u.block.first == base + 32*i && u.block.rate == 44100);
    }
  }
  assert(frame_start(&s, 5, UINT64_MAX-63, 48000));
  assert(frame_next(&s, &t));
  assert(!frame_next(&s, &t) && !frame_next(&s, &t));
  assert(s.next.block.first == UINT64_MAX-31 && t.block.first == UINT64_MAX-63);
  assert(frame_start(&s, 6, 3200, 48000) && frame_next(&s, &t));
  assert(t.epoch == 6 && t.block.first == 3200);
  puts("epoch,start,rate,tick,accepted,first,frames");
  trace(7, 3200, 48000, 3);
  trace(8, 4294967232, 44100, 4);
  trace(UINT64_C(9007199254740993), UINT64_MAX-95, 48000, 3);
}
