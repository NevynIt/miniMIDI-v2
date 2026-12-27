#include "oled.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void flush(oled *o) {
  for (unsigned k = 0; k < 33; k++) {
    px_result rc = oled_step(o);
    if (rc == PX_IDLE)
      return;
    assert(rc == PX_DONE || rc == PX_MORE);
  }
  assert(0);
}
int main(void) {
  oled a, b;
  uint8_t x[1026], y[1024] = {0};
  memset(x, 0xa5, sizeof x);
  assert(oled_init(&a, x + 1, 1023) == PX_SHORT);
  assert(oled_init(&a, x + 1, 1024) == PX_OK);
  assert(oled_init(&b, y, 1024) == PX_OK);
  flush(&a);
  assert(a.sink.completed == 8 && x[0] == 165 && x[1025] == 165);
  assert(!memcmp(x + 1, y, 1024));
  assert(oled_line(&a, 8, "", 0, 0) == PX_INVALID);
  assert(oled_line(&a, 0, "X", 22, 0) == PX_INVALID);
  assert(oled_line(&a, 0, "X", 1, 2) == PX_INVALID);
  assert(oled_line(&a, 0, "ABC?", 4, 0) == PX_INVALID);
  assert(oled_line(&a, 0, NULL, 0, 0) == PX_INVALID);
  assert(oled_step(&a) == PX_IDLE && a.rows[0][0] == ' ');
  char name[] = "ABCDEFGHIJKLMNOPQRS+-";
  assert(oled_line(&a, 7, name, 21, 0) == PX_OK);
  name[0] = 'Z';
  a.serial = UINT32_MAX;
  assert(oled_step(&a) == PX_MORE && a.sink.cursor == 256 && a.serial == 1);
  uint8_t frozen[128];
  memcpy(frozen, a.page, 128);
  assert(frozen[1] == 126 && frozen[115] == 8 && frozen[117] == 62 &&
         frozen[125] == 8);
  for (unsigned i = 0; i < 100; i++)
    assert(oled_line(&a, 7, i % 2 ? "B" : "C", 1, 0) == PX_OK);
  assert(oled_line(&a, 0, "D", 1, 1) == PX_OK);
  for (unsigned k = 0; k < 3; k++) {
    assert(oled_step(&a) == (k == 2 ? PX_DONE : PX_MORE));
    assert(!memcmp(a.page, frozen, 128));
  }
  assert(!memcmp(x + 1 + 7 * 128, frozen, 128));
  flush(&a);
  assert(a.sink.completed == 11 && x[1] == 255 && x[2] == 128 &&
         x[898] == 127 && x[899] == 73);
  assert(oled_line(&a, 7, "B", 1, 0) == PX_OK && oled_step(&a) == PX_IDLE);
  assert(oled_line(&a, 7, "A", 1, 0) == PX_OK);
  assert(oled_line(&a, 7, "B", 1, 0) == PX_OK);
  assert(oled_step(&a) == PX_IDLE && a.sink.completed == 11);
  for (unsigned i = 0; i < 1024; i++)
    assert(!y[i]);
  assert(oled_line(&b, 0, "BIOS", 4, 1) == PX_OK);
  flush(&b);
  assert(y[0] == 255 && y[2] == 182 && x[2] == 128 && x[1025] == 165);
  printf("PASS refusals, wrap, immutable page, burst, revert, isolation. "
         "oled=%zu bytes\n",
         sizeof a);
}
