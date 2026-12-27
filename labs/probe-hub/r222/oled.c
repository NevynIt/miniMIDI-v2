#include "oled.h"
#include "font.inc"
static const uint8_t extra[][5] = {{8, 8, 62, 8, 8}, {8, 8, 8, 8, 8}, {0}};
static const uint8_t *glyph(char c) {
  if (c >= '0' && c <= '9')
    return glyphs[c - '0'];
  if (c >= 'A' && c <= 'Z')
    return glyphs[c - 'A' + 10];
  return c == '+' ? extra[0] : c == '-' ? extra[1] : c == ' ' ? extra[2] : 0;
}
px_result oled_init(oled *o, uint8_t *target, uint32_t n) {
  if (!o || !target)
    return PX_INVALID;
  px_view v = {target, n, 128, 128, 64, PX_PAGE, 0};
  px_result rc = px_init(&o->sink, PX_OLED, &v, 255);
  if (rc != PX_OK)
    return rc;
  o->dirty = 255;
  o->inverse = o->next = 0;
  o->serial = 0;
  for (unsigned y = 0; y < OLED_PAGES; y++)
    for (unsigned x = 0; x < OLED_COLS; x++)
      o->rows[y][x] = ' ';
  return PX_OK;
}
px_result oled_line(oled *o, unsigned y, const char *s, unsigned n,
                    unsigned inv) {
  if (!o || !s || y >= OLED_PAGES || n > OLED_COLS || inv > 1)
    return PX_INVALID;
  for (unsigned i = 0; i < n; i++)
    if (!glyph(s[i]))
      return PX_INVALID;
  unsigned bit = 1u << y;
  if (((o->inverse >> y) & 1) != inv)
    o->dirty |= bit;
  o->inverse = (o->inverse & ~bit) | (inv << y);
  for (unsigned i = 0; i < OLED_COLS; i++) {
    char c = i < n ? s[i] : ' ';
    if (c != o->rows[y][i])
      o->dirty |= bit;
    o->rows[y][i] = c;
  }
  return PX_OK;
}
px_result oled_step(oled *o) {
  if (!o || o->sink.version != PX_VERSION)
    return PX_INVALID;
  if (o->sink.active.id)
    return px_service(&o->sink, PX_QUANTUM);
  if (!o->dirty)
    return PX_IDLE;
  unsigned y = o->next;
  for (unsigned i = 0; i < OLED_PAGES; i++, y = (y + 1) % OLED_PAGES)
    if (o->dirty & (1u << y))
      break;
  unsigned mask = (o->inverse & (1u << y)) ? 255 : 0;
  uint8_t *p = o->page;
  *p++ = mask;
  for (unsigned i = 0; i < OLED_COLS; i++) {
    const uint8_t *g = glyph(o->rows[y][i]);
    for (unsigned j = 0; j < 5; j++)
      *p++ = g[j] ^ mask;
    *p++ = mask;
  }
  *p = mask;
  unsigned i = 0;
  while (i < 128 && o->page[i] == o->sink.target.data[128 * y + i])
    i++;
  if (i < 128) {
    if (++o->serial == 0)
      o->serial = 1;
    px_job job = {{o->page, 128, 128, 128, 8, PX_PAGE, 0}, o->serial, 0, 8 * y};
    px_result rc = px_submit(&o->sink, &job);
    if (rc != PX_OK)
      return rc;
  }
  o->dirty &= ~(1u << y);
  o->next = (y + 1) % OLED_PAGES;
  if (i == 128)
    return o->dirty ? PX_MORE : PX_IDLE;
  return px_service(&o->sink, PX_QUANTUM);
}
