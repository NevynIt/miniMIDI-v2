#ifndef MM_STATUS_OLED_H
#define MM_STATUS_OLED_H
#include "pixel.h"
#if PX_VERSION != 1 || PX_QUANTUM != 256
#error Requires R211 v1
#endif
#define OLED_VERSION 1u
#define OLED_COLS 21u
#define OLED_PAGES 8u
#define OLED_BYTES 1024u
typedef struct {
  px_sink sink;
  uint8_t page[128];
  char rows[OLED_PAGES][OLED_COLS];
  uint8_t inverse, dirty, next;
  uint32_t serial;
} oled;
/* RR only. Exclusive, disjoint target, initial contents arbitrary. */
px_result oled_init(oled *, uint8_t *target, uint32_t capacity);
/* Copy one entire line. ASCII capitals, digits, space, + and -. */
px_result oled_line(oled *, unsigned row, const char *text, unsigned length,
                    unsigned inverse);
/* One candidate page and at most one R211 quantum. DONE means a page
   completed. Call again until IDLE, which means all lines are current. */
px_result oled_step(oled *);
#endif
