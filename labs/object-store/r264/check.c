#include "file238.h"
#include "fixture.h"
#include "vfs264.h"
#include <assert.h>
#include <string.h>
_Alignas(64) static mm_cell pool[4];
static st_store store;
static vf_volume v;
static unsigned char media[8192], out[5][512];
static aq_range r;
static vf_handle h, w, next;
static vf_ticket t[5];
static void settle(vf_ticket x, vf_status expected) {
  for (int i = 0; i < 80; i++) {
    vf_status a = vf_collect(&v, x, &r);
    if (a != VF_BUSY) {
      assert(a == expected);
      return;
    }
    assert(!r.data && !r.length);
    st_step(&store);
  }
  assert(0);
}
static uint32_t pb(void *ctx, const fw_block *block) {
  (void)ctx;
  assert(block->clock.frames == 32);
  return vf_collect(&v, t[0], &r);
}
static uint32_t rr(void *ctx, const fw_clock *clock) {
  (void)ctx;
  (void)clock;
  return st_step(&store);
}
static uint32_t call(void *ctx, uint32_t x) {
  (void)ctx;
  (void)x;
  vf_extent e;
  return vf_range(&v, h, 0, 512, &e);
}
int main(void) {
  mm_arena arena;
  assert(mm_init(&arena, pool, 4) && st_init(&store, &arena));
  assert(!vf_init(&v, &store));
  assert(st_mount(&store, ST_SRAM, media, sizeof media, true) &&
         vf_init(&v, &store));
  char bad[36];
  memset(bad, 'a', 36);
  assert(!vf_define(&v, bad, 0, 1, 1, false, 0));
  assert(!vf_define(&v, "../x", 0, 1, 1, false, 0));
  assert(!vf_define(&v, "Song/Keys", 32, UINT32_MAX, 1, true, 0));
  assert(vf_define(&v, "Song/Keys", 32, 3000, 3000, true, 0));
  assert(!vf_define(&v, "Song/Keys", 6500, 1, 1, false, 0));
  assert(!vf_define(&v, "Overlap", 6031, 4, 4, false, 0));
  assert(vf_define(&v, "Settings", 6032, 1, 1, false, 0));
  assert(vf_open(&v, "Missing", 0, &h) == VF_MISSING);
  assert(vf_open(&v, "Settings", 1, &h) == VF_DENIED);
  assert(vf_open(&v, "Song/Keys", 3001, &h) == VF_RANGE);
  assert(vf_open(&v, "Song/Keys", 0, &h) == VF_OK);
  vf_extent e;
  assert(vf_range(&v, h, 3000, 0, &e) == VF_OK && e.offset == 3032);
  assert(vf_range(&v, h, 3000, 1, &e) == VF_RANGE && !e.length);
  assert(vf_range(&v, h, 1, UINT32_MAX, &e) == VF_RANGE);
  assert(vf_read(&v, h, 0, out[0], 511, 512, t) == VF_INVALID);
  assert(vf_read(&v, h, 0, out[0], 512, 0, t) == VF_INVALID);
  for (unsigned i = 0; i < sizeof media; i++)
    media[i] = (unsigned char)(i * 13 + 1);
  for (int i = 0; i < 4; i++)
    assert(vf_read(&v, h, 7 + i * 512, out[i], 512, 512, t + i) == VF_ACCEPTED);
  assert(vf_read(&v, h, 0, out[4], 512, 512, t + 4) == VF_BUSY);
  assert(vf_close(&v, h) == VF_BUSY);
  for (int i = 3; i >= 0; i--) {
    settle(t[i], VF_READY);
    assert(r.offset == 7u + i * 512u && r.length == 512 && r.data == out[i] &&
           !memcmp(out[i], media + 32 + r.offset, 512));
    assert(vf_collect(&v, t[i], &r) == VF_STALE && !r.data);
  }
  unsigned char newdata[2300];
  memset(newdata, 222, sizeof newdata);
  assert(vf_open(&v, "Song/Keys", 2300, &w) == VF_OK);
  assert(vf_open(&v, "Song/Keys", 50, &next) == VF_BUSY);
  assert(vf_write(&v, h, 0, newdata, 1, 1, t) == VF_DENIED);
  assert(vf_read(&v, w, 0, newdata, 1, 1, t) == VF_DENIED);
  assert(vf_write(&v, w, 0, newdata, 2300, 2049, t) == VF_INVALID);
  assert(vf_write(&v, w, 0, newdata, 2300, 2048, t + 4) == VF_ACCEPTED);
  assert(vf_cancel(&v, t[0]) == VF_STALE);
  assert(vf_replace(&v, w, t) == VF_BUSY);
  settle(t[4], VF_READY);
  assert(vf_replace(&v, w, t) == VF_RANGE);
  assert(vf_write(&v, w, 2049, newdata, 252, 251, t) == VF_RANGE);
  assert(vf_write(&v, w, 2048, newdata + 2048, 252, 252, t) == VF_ACCEPTED);
  settle(*t, VF_READY);
  assert(vf_replace(&v, w, t) == VF_ACCEPTED);
  assert(st_step(&store) == ST_TAKE && st_step(&store) == ST_PUBLISH);
  assert(vf_open(&v, "Song/Keys", 0, &next) == VF_OK);
  settle(*t, VF_READY);
  assert(vf_stat(&v, next, &e) == VF_OK && e.revision == 1);
  assert(vf_close(&v, next) == VF_OK);
  assert(vf_open(&v, "Song/Keys", 0, &next) == VF_OK);
  assert(vf_stat(&v, next, &e) == VF_OK && e.revision == 2 &&
         e.length == 2300 && e.offset == 3032);
  assert(vf_stat(&v, h, &e) == VF_OK && e.revision == 1 && e.length == 3000);
  assert(vf_read(&v, h, 0, out[0], 1, 1, t) == VF_ACCEPTED);
  assert(vf_read(&v, next, 0, out[1], 1, 1, t + 1) == VF_ACCEPTED);
  settle(*t, VF_READY);
  settle(t[1], VF_READY);
  assert(out[0][0] == media[32] && out[1][0] == 222 &&
         !memcmp(media + 3032, newdata, 2300));
  for (unsigned i = 0; i < sizeof media; i++)
    if (i < 3032 || i >= 5332)
      assert(media[i] == (unsigned char)(i * 13 + 1));
  assert(vf_close(&v, w) == VF_OK &&
         vf_open(&v, "Song/Keys", 1, &w) == VF_BUSY);
  assert(vf_close(&v, h) == VF_OK && vf_open(&v, "Song/Keys", 1, &w) == VF_OK);
  assert(h.slot == w.slot && vf_close(&v, h) == VF_STALE);
  assert(vf_write(&v, w, 0, newdata, 1, 1, t) == VF_ACCEPTED);
  settle(*t, VF_READY);
  assert(vf_close(&v, w) == VF_OK && vf_close(&v, next) == VF_OK);
  vf_handle handles[VF_MAX];
  for (int i = 0; i < 8; i++)
    assert(vf_open(&v, "Song/Keys", 0, handles + i) == VF_OK);
  assert(vf_open(&v, "Song/Keys", 0, &next) == VF_BUSY);
  for (int i = 0; i < 8; i++)
    assert(vf_close(&v, handles[i]) == VF_OK);
  assert(vf_open(&v, "Song/Keys", 1, &w) == VF_OK);
  assert(vf_write(&v, w, 0, newdata, 1, 1, t) == VF_ACCEPTED);
  settle(*t, VF_READY);
  assert(vf_replace(&v, w, t) == VF_ACCEPTED);
  store.fail_next = true;
  settle(*t, VF_FAILED);
  assert(vf_close(&v, w) == VF_OK);
  assert(vf_open(&v, "Song/Keys", 0, &next) == VF_OK);
  assert(vf_stat(&v, next, &e) == VF_OK && e.revision == 2 && e.offset == 3032);
  assert(vf_close(&v, next) == VF_OK);
  assert(vf_open(&v, "Song/Keys", 1, &w) == VF_DENIED);
  v.handles[0].generation = UINT32_MAX - 1;
  assert(vf_open(&v, "Settings", 0, &h) == VF_OK && h.generation == UINT32_MAX);
  assert(vf_close(&v, h) == VF_OK);
  assert(vf_open(&v, "Settings", 0, &h) == VF_OK && h.slot == 1);
  assert(vf_close(&v, h) == VF_OK);
  puts("PASS failed flush preserves bank B, write fault blocks reuse, "
       "exhausted handle slot skipped");
  puts(
      "PASS 8 handles, 4 transfers, reverse collect, stale generations, range, "
      "overlap, sequential replace, old reader pin, abandoned writer, guards");
  st_remove(&store);
  FILE *file = fopen("Wood.wav", "rb");
  assert(file);
  assert(st_mount(&store, ST_FILE, NULL, 3244, false) && vf_init(&v, &store));
  assert(vf_define(&v, "Wood.wav", 0, 3244, 3244, false, 0));
  assert(vf_open(&v, "Wood.wav", 0, &h) == VF_OK);
  assert(vf_close(&v, handles[0]) == VF_STALE);
  assert(vf_read(&v, h, 0, out[0], 512, 512, t) == VF_ACCEPTED);
  fw_entries api = {FW_VERSION, pb, rr, call};
  fw_fixture fixture = {
      .version = FW_FIXTURE_VERSION, .rate = 48000, .blocks = 4};
  fw_row rows[4];
  for (unsigned i = 0; i < 100; i++) {
    fixture.first = i * 128;
    assert(fw_run(&api, NULL, &fixture, rows) == FW_OK);
    for (int j = 0; j < 4; j++)
      assert(rows[j].pb == VF_BUSY && rows[j].call == VF_OK &&
             rows[j].rr == (i || j > 1 ? ST_PENDING
                            : j == 0   ? ST_TAKE
                                       : ST_POST));
  }
  assert(st_worker(&store, st_stdio, file));
  settle(*t, VF_READY);
  assert(!memcmp(r.data, "RIFF", 4));
  assert(vf_read(&v, h, 1, out[0], 512, 512, t) == VF_ACCEPTED);
  assert(st_step(&store) == ST_TAKE && st_step(&store) == ST_POST);
  st_remove(&store);
  assert(vf_open(&v, "Wood.wav", 0, &w) == VF_OFFLINE &&
         vf_close(&v, h) == VF_BUSY);
  assert(vf_collect(&v, *t, &r) == VF_BUSY && !r.data);
  assert(st_worker(&store, st_stdio, file));
  settle(*t, VF_OFFLINE);
  assert(!r.data && !r.length && vf_close(&v, h) == VF_OK);
  fclose(file);
  printf("PASS 400 PB polls and callable ranges with file lane withheld, exact "
         "completion, detach, late ACK. Host volume %zu B\n",
         sizeof v);
}
