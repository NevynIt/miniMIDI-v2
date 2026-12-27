#include "oled.h"
/* UI snapshots only. No BIOS or player implementation. */
static oled screen[2];
static uint8_t ram[2][OLED_BYTES];
static const char *const frames[][8] = {
    {"  MINIMIDI   PLAYER", "", "  PICK    SF2 PIANO", "          DS  BELLS",
     "", "  LIVE    SF2 PIANO", "  VOICES  02", "  PLAY       BAR 008"},
    {"  MINIMIDI   PLAYER", "", "          SF2 PIANO", "  PICK    DS  BELLS",
     "", "  LIVE    SF2 PIANO", "  VOICES  02", "  PLAY       BAR 008"},
    {"  MINIMIDI   PLAYER", "", "          SF2 PIANO", "  PICK    DS  BELLS",
     "", "  LIVE    DS  BELLS", "  VOICES  04", "  PLAY       BAR 009"},
    {"  MINIMIDI   PLAYER", "", "       PANIC", "", "    VOICES CLEARED", "",
     "  PRESS PLAY TO ARM", "  STOP"},
    {"  BIOS    RECOVERY", "", "  SYSTEM CHECK", "", "  USB     READY",
     "  BOOT    MANUAL", "", "  WAITING"}};
unsigned select_frame(unsigned id) {
  if (id >= 5)
    return PX_INVALID;
  oled *o = screen + (id == 4);
  for (unsigned y = 0; y < 8; y++) {
    const char *t = frames[id][y];
    unsigned n = 0;
    while (n < 21 && t[n])
      n++;
    unsigned inv = y == 0 || (id == 0 && y == 2) ||
                   ((id == 1 || id == 2) && y == 3) || (id == 3 && y == 2);
    px_result rc = oled_line(o, y, t, n, inv);
    if (rc)
      return rc;
  }
  return PX_OK;
}
unsigned tick(void) { return oled_step(screen); }
unsigned info(unsigned k) {
  switch (k) {
  case 0:
    return screen->dirty;
  case 1:
    return screen->sink.completed;
  case 2:
    return screen->sink.cursor;
  case 3:
    return screen->sink.active.id ? screen->sink.active.y / 8 : 8;
  default:
    return 0;
  }
}
uint8_t *pixels(unsigned bios) { return ram[bios != 0]; }
unsigned reset(void) {
  for (unsigned i = 0; i < 2; i++) {
    for (unsigned x = 0; x < OLED_BYTES; x++)
      ram[i][x] = 0;
    if (oled_init(screen + i, ram[i], OLED_BYTES))
      return PX_INVALID;
  }
  if (select_frame(4))
    return PX_INVALID;
  for (unsigned i = 0; i < 33; i++)
    if (oled_step(screen + 1) == PX_IDLE)
      return select_frame(0);
  return PX_INVALID;
}
#ifdef NATIVE
#include <assert.h>
#include <stdio.h>
static void dump(void) {
  for (unsigned x = 0; x < OLED_BYTES; x++)
    printf("%02x", ram[0][x]);
  puts("");
}
int main(void) {
  assert(reset() == PX_OK);
  for (unsigned i = 0; i < 4; i++) {
    assert(select_frame(i) == PX_OK);
    for (unsigned k = 0; k < 33; k++) {
      unsigned rc = tick();
      printf("%u,%u,%u,%u,%u,%u,%u,", i, k, rc, info(0), info(1), info(2),
             info(3));
      dump();
      if (rc == PX_IDLE)
        break;
      assert(k < 32 && (rc == PX_DONE || rc == PX_MORE));
    }
  }
}
#endif
// Freestanding WASM helpers from R211 trace.c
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
#endif
