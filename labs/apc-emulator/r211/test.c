#include "pixel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void equal(const px_view *v, unsigned x, unsigned y, unsigned expected) {
  uint32_t c = 0;
  assert(px_get(v, x, y, &c) == PX_OK && c == expected);
}
int main(void) {
  uint8_t bytes[128] = {0}, other[128] = {0};
  px_view mono = {bytes, 5, 3, 9, 2, PX_MONO, 0};
  assert(px_put(&mono, 8, 1, 0x808080) == PX_OK && bytes[4] == 0x80);
  assert(px_put(&mono, 0, 1, 0x7f7f7f) == PX_OK && bytes[3] == 0);
  assert(px_put(&mono, 7, 0, 0x00ff00) == PX_OK && bytes[0] == 1);
  assert(px_put(&mono, 9, 0, 0) == PX_GEOMETRY);
  assert(px_get(&mono, 0, 0, NULL) == PX_INVALID);
  px_view page = {other, 12, 4, 3, 17, PX_PAGE, 0};
  assert(px_put(&page, 1, 16, 0xffffff) == PX_OK && other[9] == 1);
  assert(px_put(&page, 1, 7, 0xffffff) == PX_OK && other[1] == 128);
  assert(px_put(&page, 1, 6, 0xffffff) == PX_OK && other[1] == 192);
  assert(px_put(&page, 1, 6, 0) == PX_OK && other[1] == 128);
  px_view bad = mono;
  bad.bytes--;
  assert(px_check(&bad) == PX_SHORT);
  bad.stride = UINT32_MAX;
  assert(px_check(&bad) == PX_SHORT);
  bad.stride = 1;
  assert(px_check(&bad) == PX_GEOMETRY);
  bad.width = 0;
  assert(px_check(&bad) == PX_INVALID);
  bad = mono;
  bad.snake = 1;
  assert(px_check(&bad) == PX_INVALID);
  bad.format = 99;
  bad.snake = 0;
  assert(px_check(&bad) == PX_INVALID);
  bad = mono;
  bad.data = NULL;
  assert(px_check(&bad) == PX_INVALID);
  px_sink a = {0}, b = {0};
  assert(px_service(&a, 1) == PX_INVALID);
  assert(px_init(&a, PX_LCD, &mono, 255) == PX_INVALID);
  assert(px_init(&a, (px_kind)99, &mono, 255) == PX_INVALID);
  assert(px_init(&a, PX_OLED, &page, 255) == PX_OK);
  px_job j = {mono, 1, 0, 0};
  assert(px_submit(&a, &j) == PX_GEOMETRY);
  j.source = page;
  assert(px_submit(&a, &j) == PX_OVERLAP);
  j.source = mono;
  j.source.width = 2;
  j.x = 1;
  j.y = 7;
  bytes[0] = 0x40;
  bytes[3] = 0x80;
  assert(px_submit(&a, &j) == PX_OK && px_submit(&a, &j) == PX_INVALID);
  assert(px_service(&a, 0) == PX_INVALID && px_service(&a, 257) == PX_INVALID);
  assert(px_service(&a, 4) == PX_DONE && other[1] == 0 && other[2] == 128 &&
         other[5] == 1 && other[9] == 1);
  assert(px_service(&a, 1) == PX_IDLE);
  // Full 16-bit palette round trip over both byte orders.
  px_view be = {bytes, 2, 2, 1, 1, PX_565BE, 0},
          le = {other, 2, 2, 1, 1, PX_565LE, 0};
  uint32_t c;
  for (unsigned i = 0; i < 65536; i++) {
    bytes[0] = i >> 8;
    bytes[1] = i;
    assert(!px_get(&be, 0, 0, &c));
    assert(!px_put(&le, 0, 0, c) && other[0] == bytes[1] &&
           other[1] == bytes[0]);
    equal(&le, 0, 0, c);
  }
  // Independent strip and serpentine matrix. An error must not evict queued
  // work.
  uint8_t src[] = {255, 64, 16, 0, 255, 255, 0, 0, 255, 255, 255, 255};
  px_view wide = {src, 12, 6, 2, 2, PX_RGB, 0};
  px_view strip = {bytes, 6, 6, 2, 1, PX_RGB, 0},
          matrix = {other, 12, 6, 2, 2, PX_GRB, 1};
  assert(px_init(&a, PX_STRIP, &wide, 255) == PX_GEOMETRY);
  assert(!px_init(&a, PX_STRIP, &strip, 120) &&
         !px_init(&b, PX_MATRIX, &matrix, 255));
  px_job first = {wide, 1, 0, 0};
  first.source.height = 1;
  assert(!px_submit(&a, &first));
  assert(px_service(&a, 1) == PX_MORE);
  first.id = 2;
  assert(!px_submit(&a, &first));
  first.id = 3;
  assert(!px_submit(&a, &first));
  first.id = 4;
  first.x = 65535;
  assert(px_submit(&a, &first) == PX_GEOMETRY);
  assert(a.skipped == 1 && a.replaced == 2 && a.pending.id == 3 &&
         a.active.id == 1 && a.cursor == 1);
  j = (px_job){wide, 7, 0, 0};
  assert(!px_submit(&b, &j) && px_service(&b, 256) == PX_DONE);
  assert(other[0] == 64 && other[1] == 255 && other[6] == 255 &&
         other[9] == 0 && other[11] == 255);
  equal(&matrix, 0, 1, 255);
  assert(a.cursor == 1 && a.completed == 0 && b.completed == 1 && !b.skipped);
  assert(px_service(&a, 256) == PX_DONE && a.pending.id == 3 && a.last_id == 1);
  equal(&strip, 0, 0, 0x781e07);
  assert(px_service(&a, 1) == PX_MORE);
  px_cancel(&a);
  assert(px_service(&a, 1) == PX_IDLE && b.last_id == 7);
  first.x = 0;
  assert(!px_submit(&a, &first) && px_service(&a, 2) == PX_DONE);
  // All six encodings as sources for all six destination encodings, odd width
  // and height.
  const unsigned stride[] = {0, 3, 11, 19, 19, 28, 28};
  uint8_t x[256], y[256];
  for (unsigned i = 1; i <= 6; i++)
    for (unsigned k = 1; k <= 6; k++) {
      memset(x, 0, sizeof x);
      memset(y, 0x55, sizeof y);
      px_view from = {x, sizeof x, stride[i], 9, 9, i, i == 6},
              to = {y, sizeof y, stride[k], 9, 9, k, k == 6};
      for (unsigned n = 0; n < 81; n++)
        assert(!px_put(&from, n % 9, n / 9, n % 2 ? 0xffffff : 0));
      assert(!px_init(&a,
                      k <= 2   ? PX_OLED
                      : k <= 4 ? PX_LCD
                               : PX_MATRIX,
                      &to, 255));
      j = (px_job){from, 1, 0, 0};
      assert(!px_submit(&a, &j));
      for (unsigned n = 0; n < 81; n++)
        assert(px_service(&a, 1) == (n == 80 ? PX_DONE : PX_MORE));
      for (unsigned n = 0; n < 81; n++)
        equal(&to, n % 9, n / 9, n % 2 ? 0xffffff : 0);
      assert(y[stride[k] - 1] == 0x55);
    }
  printf("36 conversion pairs, 65536 RGB565 values, tile edges, isolation, "
         "refusals and recovery passed. view/job/sink %zu/%zu/%zu bytes\n",
         sizeof(px_view), sizeof(px_job), sizeof(px_sink));
}
