/* Fake panel and action log. No physical input or session mutation. */
#include "panel.h"
static hc_port port;
static hc_batch batch;
static panel_state panel;
static panel_output actions;
static uint32_t now;
static uint8_t page;
static uint32_t rr(void *state, const fw_clock *c) {
  return panel_rr(state, &batch, c->first + now % 32, page, 7, &actions);
}
unsigned begin(unsigned ms) {
  if (ms < 1 || ms > 1000)
    return 1;
  port = (hc_port){0};
  panel = (panel_state){0};
  now = page = actions.count = 0;
  return hc_attach(&port, 42, 1, 48000) ||
         panel_open(&panel, 42, 1, 15, 48 * ms);
}
/* 0 advance only, 1 key, 2 modifier, 3 dial, 4 navigate, 5 device loss. */
unsigned step(unsigned op, int value, unsigned ms) {
  if (ms > 1000 || now > UINT32_MAX - 48032 || op > 5)
    return 1;
  now += ms * 48;
  fw_clock c = {now & ~31u, 48000, FW_FRAMES};
  hc_report r = {.session = 1,
                 .offset = now % 32,
                 .kind = op == 3   ? HC_ENCODER
                         : op == 5 ? HC_DEVICE
                                   : HC_BUTTON,
                 .id = op == 2 ? 15 : 0,
                 .x = value};
  batch.count = 0;
  if (op == 4)
    page ^= 1;
  else if (op && hc_input(&port, &c, r, 0, &batch))
    return 1;
  fw_rr turn = rr;
  return turn(&panel, &c);
}
int field(unsigned i, unsigned col) {
  switch (col) {
  case 0:
    return actions.count;
  case 1:
    return now;
  case 2:
    return page;
  case 3:
    return panel.down;
  case 4:
    return panel.online;
  }
  if (i >= actions.count)
    return 0;
  const panel_action *a = actions.actions + i;
  switch (col) {
  case 5:
    return a->frame;
  case 6:
    return a->kind;
  case 7:
    return a->id;
  case 8:
    return a->delta;
  case 9:
    return a->shift;
  case 10:
    return a->page;
  default:
    return a->focus;
  }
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
  assert(!begin(400));
  int op, v, ms;
  while (scanf("%d%d%d", &op, &v, &ms) == 3) {
    assert(!step(op, v, ms));
    for (unsigned i = 0; i < actions.count; i++) {
      for (unsigned k = 5; k <= 11; k++)
        printf("%d%c", field(i, k), k == 11 ? '\n' : ',');
    }
  }
}
#endif
