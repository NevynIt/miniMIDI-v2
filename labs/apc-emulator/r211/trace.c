// R204 doubles and frame sources used only by the replay, never the provider.
#include "fixture.h"
#include "pixel.h"
static px_sink sink;
static uint8_t lcd[115200], raw[115200], card[128 * 64 * 3],
    colors[128 * 64 * 3];
static uint32_t first, id, budget, midi, last;
static px_view input;
uint8_t *capture(void) { return lcd; }
uint8_t *wire(void) { return raw; }
uint32_t info(unsigned key) {
  switch (key) {
  case 0:
    return sink.target.width;
  case 1:
    return sink.target.height;
  case 2:
    return sink.target.stride;
  case 3:
    return sink.target.bytes;
  case 4:
    return sink.cursor;
  case 5:
    return sink.active.id;
  case 6:
    return sink.pending.id;
  case 7:
    return sink.last_id;
  case 8:
    return sink.skipped;
  case 9:
    return sink.replaced;
  case 10:
    return first;
  case 11:
    return midi;
  case 12:
    return last;
  case 13:
    return sink.completed;
  default:
    return 0;
  }
}
uint32_t color(unsigned i) {
  uint32_t c = 0;
  px_get(&sink.target, i % sink.target.width, i / sink.target.width, &c);
  return c;
}
uint32_t submit(unsigned broken) {
  px_job j = {input, ++id, 0, 0};
  if (broken)
    j.source.stride = 0;
  return px_submit(&sink, &j);
}
uint32_t reset(unsigned mode, unsigned limit) {
  px_view v = {raw, 0, 0, 0, 0, 0, 0};
  px_kind kind;
  switch (mode) {
  case 0:
    kind = PX_OLED;
    v.width = 128;
    v.height = 64;
    v.stride = 130;
    v.format = PX_PAGE;
    break;
  case 1:
    kind = PX_STRIP;
    v.width = 25;
    v.height = 1;
    v.stride = 75;
    v.format = PX_RGB;
    break;
  case 2:
    kind = PX_MATRIX;
    v.width = 8;
    v.height = 8;
    v.stride = 26;
    v.format = PX_GRB;
    v.snake = 1;
    break;
  case 3:
    kind = PX_LCD;
    v.width = 240;
    v.height = 240;
    v.stride = 480;
    v.format = PX_565BE;
    break;
  default:
    return PX_INVALID;
  }
  v.bytes = v.stride * (mode ? v.height : 8);
  for (unsigned i = 0; i < v.bytes; i++)
    raw[i] = 0;
  if (mode == 3)
    input = (px_view){lcd, sizeof lcd, 480, 240, 240, PX_565BE, 0};
  else {
    input = (px_view){mode ? colors : card,
                      sizeof card,
                      v.width * 3u,
                      v.width,
                      v.height,
                      PX_RGB,
                      0};
    for (unsigned y = 0; y < v.height; y++)
      for (unsigned x = 0; x < v.width; x++) {
        unsigned a = x + y * v.width;
        unsigned c =
            mode ? ((255 - 3 * a) << 16) | ((a * 33 % 256) << 8) | (a * 9 % 256)
                 : ((x == 0 || x == 127 || y == 0 || y == 63 ||
                     ((x % 8) < 6 && y > 9 + (x / 8 * 19) % 43 && y < 57))
                        ? 0xffffff
                        : 0);
        px_put(&input, x, y, c);
      }
  }
  first = id = midi = last = 0;
  if (px_init(&sink, kind, &v, limit) != PX_OK)
    return PX_INVALID;
  return submit(0);
}
static uint32_t pb(void *s, const fw_block *b) {
  (void)s;
  // R157 top-left pad, USB header 19 removed at MIDI boundary.
  if (b->count)
    midi = (0x19u << 24) | (b->events[0].status << 16) | (b->events[0].a << 8) |
           b->events[0].b;
  return midi;
}
static uint32_t call(void *s, uint32_t a) {
  (void)s;
  return a;
}
static uint32_t rr(void *s, const fw_clock *clock) {
  (void)clock;
  return px_service(s, budget);
}
uint32_t tick(unsigned n) {
  const fw_entries entries = {FW_VERSION, pb, rr, call};
  fw_fixture f = {FW_FIXTURE_VERSION,  48000, first, 1, !first,
                  {{0, {0x90, 32, 5}}}};
  fw_row rows[FW_BLOCK_CAP];
  budget = n;
  if (fw_run(&entries, &sink, &f, rows) != FW_OK)
    return PX_INVALID;
  first += rows[0].clock.frames;
  return last = rows[0].rr;
}
#ifdef __wasm__
#include <stddef.h>
void *memset(void *d, int c, size_t n) {
  uint8_t *p = d;
  while (n--)
    *p++ = c;
  return d;
}
void *memcpy(void *d, const void *s, size_t n) {
  uint8_t *p = d;
  const uint8_t *q = s;
  while (n--)
    *p++ = *q++;
  return d;
}
#else
#include <assert.h>
#include <stdio.h>
int main(void) {
  assert(fread(lcd, 1, sizeof lcd, stdin) == sizeof lcd);
  for (unsigned mode = 0; mode < 4; mode++) {
    assert(!reset(mode, 255));
    assert(tick(7) == PX_MORE);
    assert(!submit(0) && submit(1) == PX_GEOMETRY && !submit(0));
    assert(info(5) == 1 && info(6) == 4 && info(9) == 2);
    while (tick(256) == PX_MORE) {
    }
    assert(info(7) == 1 && info(6) == 4);
    while (tick(256) == PX_MORE) {
    }
    assert(info(7) == 4 && info(13) == 2 && midi == 0x19902005);
    printf("%u,%u,%u,%u,%u,%u,%u,%u,%08x\n", mode, info(3), first, info(7),
           info(8), info(9), info(12), info(13), midi);
    char path[] = "build/0.bin";
    path[6] += mode;
    FILE *fp = fopen(path, "wb");
    assert(fp && fwrite(raw, 1, info(3), fp) == info(3));
    fclose(fp);
  }
}
#endif
