#include "fixture.h"
#include "named269.h"
#include <assert.h>
#include <string.h>
_Alignas(64) static mm_cell pool[4];
static st_store h;
static p24 s;
static unsigned char ram[4096], src[3244], out[64];
static FILE *file;
static void service(unsigned n) {
  for (unsigned j = 0; j < n; j++) {
    p24_service(&s);
    if (file)
      st_worker(&h, st_stdio, file);
  }
}
static void silent(uint64_t frame) {
  memset(out, 99, 64);
  assert(!p24_block(&s, frame, out));
  for (unsigned i = 0; i < 64; i++)
    assert(!out[i]);
}
static uint32_t pb(void *ctx, const fw_block *b) {
  (void)ctx;
  assert(b->clock.frames == 32);
  return p24_block(&s, b->clock.first, out);
}
static uint32_t rr(void *ctx, const fw_clock *c) {
  (void)ctx;
  (void)c;
  p24_service(&s);
  return s.used;
}
static uint32_t call(void *ctx, uint32_t x) {
  (void)ctx;
  return x;
}
int main(void) {
  mm_arena a;
  assert(mm_init(&a, pool, 4) && st_init(&h, &a));
  assert(!p24_named(&h, "absent-269.wav"));
  file = p24_named(&h, "Wood.wav");
  assert(file && h.size == sizeof src);
  rewind(file);
  assert(fread(src, 1, sizeof src, file) == sizeof src);
  assert(!p24_open(&s, &h, ram, 4096, 44, 51, 16, 32, false, true));
  assert(!p24_open(&s, &h, ram, 128, 44, 50, 2, 2, false, true));
  assert(!p24_open(&s, &h, ram, 4096, 44, 50, 16, 32, true, false));
  assert(p24_open(&s, &h, ram, 37 * 64, 44, 50, 16, 32, false, true));
  assert(!p24_arm(&s, 32));
  service(30);
  assert(s.state == P24_READY && s.used == 32 && !s.position);
  assert(!p24_arm(&s, 63) && p24_arm(&s, 64));
  silent(0);
  silent(32);
  for (unsigned i = 0; i < 250; i++) {
    assert(p24_block(&s, (i + 2) * 32, out) &&
           !memcmp(src + 44 + i % 50 * 64, out, 64));
    service(2);
  }
  assert(!s.misses);
  // Reach an in-flight file request and withhold the worker.
  for (int i = 0; i < 64 && !s.pending; i++) {
    assert(p24_block(&s, (252 + i) * 32, out));
    p24_service(&s);
  }
  assert(s.pending);
  p24_service(&s);
  p24_service(&s);
  p24_stop(&s);
  assert(!p24_seek(&s, 49));
  for (int i = 0; i < 100; i++)
    p24_service(&s);
  assert(s.pending && st_worker(&h, st_stdio, file));
  service(1);
  assert(!s.pending && !p24_seek(&s, 50) && p24_seek(&s, 49));
  service(50);
  assert(p24_arm(&s, 32000));
  for (unsigned i = 0; i < 80; i++) {
    assert(p24_block(&s, 32000 + i * 32, out) &&
           !memcmp(src + 44 + ((49 + i) % 50) * 64, out, 64));
    service(2);
  }
  p24_stop(&s);
  service(10);
  assert(!s.pending);
  st_remove(&h);
  fclose(file);
  file = NULL;
  puts("PASS Wood.wav read-only, prime/arm, 37-block ring vs 50-block loop, 5 "
       "wraps, withheld file ACK, seek to 49 and wrap");
  assert(st_mount(&h, ST_FLASH, src, sizeof src, false));
  assert(p24_open(&s, &h, ram, 4096, 44, 50, 16, 32, false, false));
  service(100);
  assert(p24_arm(&s, 0));
  for (unsigned i = 0; i < 32; i++)
    assert(p24_block(&s, i * 32, out) && !memcmp(out, src + 44 + i * 64, 64));
  fw_entries api = {FW_VERSION, pb, rr, call};
  fw_fixture fixture = {
      .version = FW_FIXTURE_VERSION, .rate = 48000, .first = 1024, .blocks = 4};
  fw_row rows[4];
  assert(fw_run(&api, NULL, &fixture, rows) == FW_OK);
  for (unsigned i = 0; i < 4; i++)
    assert(!rows[i].pb && !rows[i].rr);
  assert(s.position == 32 && s.misses == 4);
  service(100);
  for (unsigned i = 32; i < 50; i++)
    assert(p24_block(&s, (i + 4) * 32, out) &&
           !memcmp(out, src + 44 + i * 64, 64));
  assert(s.state == P24_DONE && !s.pending);
  silent(1728);
  assert(p24_seek(&s, 0));
  service(100);
  assert(p24_arm(&s, 1760));
  silent(1792);
  assert(s.state == P24_ERROR);
  assert(p24_open(&s, &h, ram, 4096, 44, 50, 16, 32, false, false));
  service(3);
  st_remove(&h);
  silent(0);
  service(4);
  assert(s.state == P24_ERROR && !s.pending);
  puts("PASS T05 four empty blocks, hold cursor, exact resume, EOF, missed arm "
       "and removal");
  file = tmpfile();
  assert(file && st_mount(&h, ST_FILE, NULL, 3200, true));
  assert(p24_open(&s, &h, ram, 2048, 0, 50, 4, 16, true, false) &&
         p24_arm(&s, 0));
  for (unsigned i = 0; i < 39; i++) {
    memcpy(out, src + 44 + i * 64, 64);
    assert(p24_block(&s, i * 32, out));
    service(1);
  }
  p24_stop(&s);
  assert(s.state == P24_DRAIN);
  service(40);
  assert(s.state == P24_DONE && s.flush && !s.pending && s.next == 39 &&
         !s.used);
  assert(ftell(file) == 39 * 64);
  rewind(file);
  assert(fread(ram, 1, 39 * 64, file) == 39 * 64 &&
         !memcmp(ram, src + 44, 39 * 64));
  st_remove(&h);
  fclose(file);
  file = NULL;
  assert(st_mount(&h, ST_SRAM, src, sizeof src, true));
  assert(!p24_open(&s, &h, src + 64, 2048, 0, 50, 4, 16, true, false));
  assert(p24_open(&s, &h, ram, 2048, 0, 50, 4, 16, true, false) &&
         p24_arm(&s, 0));
  assert(p24_block(&s, 0, out));
  p24_stop(&s);
  service(4);
  assert(s.state == P24_DRAIN && s.next == 1);
  h.fail_next = true;
  service(6);
  assert(s.state == P24_ERROR && h.write_error);
  printf("PASS early stop, partial drain, 2496 exact bytes and flush failure. "
         "Host descriptor %zu B\n",
         sizeof s);
}
