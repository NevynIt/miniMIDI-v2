#include "file238.h"
#include "fixture.h"
#include <assert.h>
#include <string.h>
_Alignas(64) static mm_cell pool[4];
static st_store s;
static unsigned char media[8192], a[2048], b[2048], source[8192];
static aq_range r;
static aq_token t, u, f;
static FILE *file;
static void complete(aq_token x, aq_status want) {
  for (int i = 0; i < 100; i++) {
    aq_status v = st_poll(&s, x, &r);
    if (v != AQ_BUSY) {
      assert(v == want);
      if (v != AQ_READY)
        assert(!r.data && !r.length);
      return;
    }
    assert(!r.data && !r.length);
    if (st_step(&s) == ST_POST) {
      assert(st_step(&s) == ST_PENDING);
      assert(st_worker(&s, st_stdio, file));
      assert(!st_worker(&s, st_stdio, file));
      assert(st_poll(&s, x, &r) == AQ_BUSY);
    }
  }
  assert(0);
}
static void retire(aq_token x) {
  assert(st_retire(&s, x) == AQ_ACCEPTED && st_poll(&s, x, &r) == AQ_ERROR &&
         !r.data);
}
static void exercise(st_kind kind) {
  bool disk = kind == ST_FILE;
  memcpy(media, source, sizeof media);
  if (disk) {
    file = tmpfile();
    assert(file && fwrite(media, 1, sizeof media, file) == sizeof media);
  }
  assert(
      st_mount(&s, kind, disk ? NULL : media, sizeof media, kind != ST_FLASH));
  s.delay = 3;
  assert(st_submit(&s, ST_READ, 0, a, sizeof a, 0, &t) == AQ_ERROR);
  assert(st_submit(&s, ST_READ, 0, a, 2049, 2049, &t) == AQ_ERROR);
  assert(st_submit(&s, ST_READ, 0, a, 7, 8, &t) == AQ_ERROR);
  assert(st_submit(&s, ST_READ, UINT32_MAX, a, sizeof a, 1, &t) == AQ_ERROR);
  if (!disk)
    assert(st_submit(&s, ST_COPY, 10, media, 64, 64, &t) == AQ_ERROR);
  assert(st_submit(&s, ST_READ, 8191, a, 1, 1, &t) == AQ_ACCEPTED);
  complete(t, AQ_READY);
  assert(r.length == 1 && r.offset == 8191 && r.data[0] == source[8191]);
  retire(t);
  st_stream stream = {s.session, 509, false};
  assert(st_next(&s, &stream, a, sizeof a, 2048, &t) == AQ_ACCEPTED);
  assert(st_next(&s, &stream, a + 2047, 1, 1, &u) == AQ_BUSY &&
         stream.next == 2557);
  assert(st_next(&s, &stream, b, sizeof b, 67, &u) == AQ_ACCEPTED &&
         stream.next == 2624);
  complete(t, AQ_READY);
  assert(r.offset == 509 && r.length == 2048 && r.session == s.session &&
         r.data == a && !memcmp(a, source + 509, 2048));
  retire(t);
  complete(u, AQ_READY);
  assert(r.offset == 2557 && r.length == 67 && !memcmp(b, source + 2557, 67));
  retire(u);
  if (!disk) {
    assert(st_submit(&s, ST_COPY, 101, b, sizeof b, 513, &t) == AQ_ACCEPTED);
    complete(t, AQ_READY);
    assert(!memcmp(b, source + 101, 513));
    retire(t);
  }
  if (kind == ST_FLASH) {
    assert(st_submit(&s, ST_WRITE, 1, a, sizeof a, 2, &t) == AQ_ERROR &&
           st_flush(&s, &t) == AQ_ERROR);
  } else {
    unsigned char expected[8192];
    memcpy(expected, source, sizeof expected);
    memset(a, 211, sizeof a);
    memset(b, 99, sizeof b);
    stream = (st_stream){s.session, 2001, true};
    assert(st_next(&s, &stream, a, sizeof a, 2048, &t) == AQ_ACCEPTED);
    assert(st_next(&s, &stream, b, sizeof b, 513, &u) == AQ_ACCEPTED);
    aq_token v;
    unsigned char last = 71;
    assert(st_submit(&s, ST_WRITE, 8191, &last, 1, 1, &v) == AQ_ACCEPTED);
    assert(st_flush(&s, &f) == AQ_ACCEPTED);
    unsigned char extra;
    assert(st_next(&s, &stream, &extra, 1, 1, &f) == AQ_BUSY &&
           stream.next == 4562);
    complete(t, AQ_READY);
    assert(r.offset == 2001 && r.length == 2048);
    retire(t);
    complete(u, AQ_READY);
    assert(r.offset == 4049 && r.length == 513);
    retire(u);
    complete(v, AQ_READY);
    retire(v);
    assert(st_poll(&s, f, &r) == AQ_BUSY);
    complete(f, AQ_READY);
    assert(!r.data && !r.length);
    retire(f);
    memcpy(expected + 2001, a, 2048);
    memcpy(expected + 4049, b, 513);
    expected[8191] = last;
    if (disk) {
      rewind(file);
      assert(fread(media, 1, sizeof media, file) == sizeof media);
    }
    assert(!memcmp(expected, media, sizeof media));
    s.fail_next = true;
    assert(st_submit(&s, ST_WRITE, 2, a, 1, 1, &t) == AQ_ACCEPTED &&
           st_flush(&s, &f) == AQ_ACCEPTED);
    complete(t, AQ_FAILED);
    retire(t);
    complete(f, AQ_FAILED);
    retire(f);
  }
  assert(st_submit(&s, ST_READ, 7, a, 64, 64, &t) == AQ_ACCEPTED);
  complete(t, AQ_READY);
  st_remove(&s);
  assert(st_poll(&s, t, &r) == AQ_FAILED && !r.data);
  assert(!st_mount(&s, ST_SRAM, media, sizeof media, true));
  retire(t);
  if (disk)
    assert(!fclose(file));
  assert(st_mount(&s, ST_SRAM, media, sizeof media, true));
  assert(st_next(&s, &stream, a, 1, 1, &t) == AQ_ERROR);
  st_remove(&s);
  printf("PASS kind %d exact reads/streams, permissions, session change, "
         "neighbour guards\n",
         kind);
}
static uint32_t pb(void *ctx, const fw_block *block) {
  (void)ctx;
  assert(block->clock.frames == 32);
  return st_poll(&s, t, &r);
}
static uint32_t rr(void *ctx, const fw_clock *clock) {
  (void)ctx;
  (void)clock;
  return st_step(&s);
}
static uint32_t call(void *ctx, uint32_t x) {
  (void)ctx;
  return x;
}
int main(void) {
  mm_arena arena;
  assert(mm_init(&arena, pool, 4) && st_init(&s, &arena));
  for (unsigned i = 0; i < sizeof source; i++)
    source[i] = (unsigned char)(i * 11 + 57);
  assert(!st_mount(&s, ST_FLASH, media, sizeof media, true));
  for (int k = 0; k <= ST_FILE; k++)
    exercise((st_kind)k);
  // A cancelled partial write must poison the FIFO barrier.
  assert(st_mount(&s, ST_SRAM, media, sizeof media, true));
  memset(media, 0, 129);
  memset(a, 123, 128);
  assert(st_submit(&s, ST_WRITE, 1, a, sizeof a, 128, &t) == AQ_ACCEPTED);
  assert(st_flush(&s, &f) == AQ_ACCEPTED);
  assert(st_step(&s) == ST_TAKE && st_step(&s) == ST_STAGE);
  assert(st_cancel(&s, t) == AQ_ACCEPTED);
  complete(t, AQ_CANCELLED);
  retire(t);
  complete(f, AQ_FAILED);
  retire(f);
  for (unsigned i = 0; i < 129; i++)
    assert(media[i] == (i >= 1 && i <= 64 ? 123 : 0));
  st_remove(&s);
  // A transport error on flush cannot be acknowledged as durable.
  assert(st_mount(&s, ST_FILE, NULL, 128, true));
  assert(st_flush(&s, &f) == AQ_ACCEPTED);
  assert(st_step(&s) == ST_TAKE && st_step(&s) == ST_POST);
  assert(st_worker(&s, NULL, NULL));
  complete(f, AQ_FAILED);
  retire(f);
  st_remove(&s);
  puts("PASS cancelled prefix remains private to candidate, poisoned drain, "
       "failed flush");
  file = fopen("Wood.wav", "rb");
  assert(file);
  assert(st_mount(&s, ST_FILE, NULL, 8192, false));
  assert(st_submit(&s, ST_READ, 0, a, 2048, 2048, &t) == AQ_ACCEPTED);
  fw_entries api = {FW_VERSION, pb, rr, call};
  fw_fixture fixture = {
      .version = FW_FIXTURE_VERSION, .rate = 48000, .blocks = 4};
  fw_row rows[4];
  for (unsigned i = 0; i < 100; i++) {
    fixture.first = i * 128;
    assert(fw_run(&api, NULL, &fixture, rows) == FW_OK);
    for (int j = 0; j < 4; j++)
      assert(rows[j].pb == AQ_BUSY && !r.data &&
             rows[j].rr == (i || j > 1 ? ST_PENDING
                            : j == 0   ? ST_TAKE
                                       : ST_POST));
  }
  st_remove(&s);
  assert(st_retire(&s, t) == AQ_BUSY && st_step(&s) == ST_PENDING);
  assert(st_worker(&s, st_stdio, file) && st_step(&s) == ST_FAIL);
  complete(t, AQ_FAILED);
  retire(t);
  assert(st_mount(&s, ST_FILE, NULL, 8192, false));
  assert(st_submit(&s, ST_READ, 3200, a, 128, 128, &t) == AQ_ACCEPTED);
  complete(t, AQ_FAILED);
  retire(t);
  assert(st_submit(&s, ST_READ, 0, a, 2048, 2048, &t) == AQ_ACCEPTED);
  complete(t, AQ_READY);
  assert(!memcmp(a, "RIFF", 4));
  retire(t);
  assert(st_submit(&s, ST_READ, 0, a, 2048, 2048, &t) == AQ_ACCEPTED);
  assert(st_step(&s) == ST_TAKE && st_step(&s) == ST_POST);
  assert(st_cancel(&s, t) == AQ_ACCEPTED && st_retire(&s, t) == AQ_BUSY);
  assert(st_worker(&s, st_stdio, file));
  complete(t, AQ_CANCELLED);
  retire(t);
  st_remove(&s);
  fclose(file);
  printf(
      "PASS PB 400x32 frames with file worker withheld, late ACK quarantine, "
      "short read, retry, cancellation. Host store %zu stream %zu\n",
      sizeof s, sizeof(st_stream));
}
