#include "bios.h"
static const char *labels[] = {"Plan 1", "Plan 2", "Diagnostics"};
static void draw(bios_work *w) {
  // Own both queues exclusively. Cancel borrowed views before recycling their
  // bytes.
  px_cancel(&w->oled);
  px_cancel(&w->rgb);
  if (w->oled.version) {
    px_job j = {{w->page, 32, 32, 32, 8, PX_PAGE, 0}, 1, 0, 0};
    for (unsigned x = 0; x < 32; x++)
      w->page[x] =
          (x < 30 && x % 10 < 8) ? (x / 10 == w->cursor ? 0xff : 0x42) : 0;
    px_submit(&w->oled, &j);
  }
  if (w->rgb.version) {
    px_job j = {{w->led, 3, 3, 1, 1, PX_RGB, 0}, 1, 0, 0};
    for (unsigned i = 0; i < 3; i++)
      w->led[i] = i == w->cursor ? 96 : 0;
    px_submit(&w->rgb, &j);
  }
}
int bios_begin(bios_owner *o, bios_work *w, b205 *b, uint32_t session,
               const px_view *oled, const px_view *rgb) {
  if (o->retired || o->work || !b->serial_up || b->used || b->bad)
    return 0;
  *w = (bios_work){.boot = b, .cursor = b->plan == 2};
  if (session && hc_attach(&w->input, 1, session, 48000) != HC_OK)
    return 0;
  if (oled && (oled->width != 32 || oled->height != 8 ||
               px_init(&w->oled, PX_OLED, oled, 255) != PX_OK))
    return 0;
  if (rgb && (rgb->width != 1 || rgb->height != 1 ||
              px_init(&w->rgb, PX_STRIP, rgb, 255) != PX_OK))
    return 0;
  o->work = w;
  draw(w);
  return 1;
}
static const char *send(b205 *b, const char *s) {
  while (*s)
    b205_byte(b, *s++);
  return b205_byte(b, 10);
}
static const char *menu(bios_work *w, int delta) {
  if (delta) {
    w->cursor = (w->cursor + (delta > 0 ? 1 : 2)) % 3;
    draw(w);
    return labels[w->cursor];
  }
  if (w->cursor == 2)
    return send(w->boot, "caps");
  char cmd[] = "set 1 1 1 0";
  cmd[6] = '0' + w->boot->board;
  cmd[8] = '1' + w->cursor;
  return send(w->boot, cmd);
}
const char *bios_input(bios_owner *o, const fw_clock *c, hc_report r) {
  bios_work *w = o->work;
  if (!w)
    return "retired";
  if (hc_input(&w->input, c, r, 0, &w->events) != HC_OK)
    return "refused";
  for (unsigned i = 0; i < w->events.count; i++) {
    const hc_event *e = w->events.events + i;
    if (e->kind == HC_ENCODER && e->id == 0 && e->value)
      return menu(w, e->value);
    if (e->kind == HC_BUTTON && e->action == HC_DOWN && e->id == 0)
      return menu(w, 0);
  }
  return "idle";
}
static int eq(const char *a, const char *b) {
  while (*b && *a == *b) {
    a++;
    b++;
  }
  return *a == *b;
}
const char *bios_line(bios_owner *o, const char *s) {
  bios_work *w = o->work;
  if (!w)
    return "retired";
  if (eq(s, "next"))
    return menu(w, 1);
  if (eq(s, "prev"))
    return menu(w, -1);
  if (eq(s, "select"))
    return menu(w, 0);
  if (eq(s, "status") || eq(s, "url") || eq(s, "caps"))
    return send(w->boot, s);
  return "unknown";
}
int bios_tick(bios_owner *o) {
  bios_work *w = o->work;
  if (!w)
    return 0;
  if (w->oled.version)
    px_service(&w->oled, 32);
  if (w->rgb.version)
    px_service(&w->rgb, 1);
  return 1;
}
int bios_handoff(bios_owner *o, bios_release release, void *ctx) {
  bios_work *w = o->work;
  if (!w || !release || w->boot->state != B205_READY)
    return 0;
  o->selected = w->boot->plan;
  o->work = 0;
  o->retired = 1;
  px_cancel(&w->oled);
  px_cancel(&w->rgb);
  w->input.online = 0;
  w->input.buttons = 0;
  w->events.count = 0;
  w->boot = 0;
  release(ctx, w);
  return 1;
}
