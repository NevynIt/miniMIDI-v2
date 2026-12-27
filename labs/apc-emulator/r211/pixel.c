#include "pixel.h"
static int rgb8(unsigned f) { return f == PX_RGB || f == PX_GRB; }
px_result px_check(const px_view *v) {
  if (!v || !v->data || !v->width || !v->height || v->format < PX_MONO ||
      v->format > PX_GRB || v->snake > 1 || (v->snake && !rgb8(v->format)))
    return PX_INVALID;
  uint32_t rows = v->height, used = v->width;
  if (v->format == PX_PAGE)
    rows = (rows + 7) / 8;
  else if (v->format == PX_MONO)
    used = (used + 7) / 8;
  else
    used *= rgb8(v->format) ? 3 : 2;
  if (v->stride < used)
    return PX_GEOMETRY;
  if ((uint64_t)(rows - 1) * v->stride + used > v->bytes ||
      (uintptr_t)v->data > UINTPTR_MAX - v->bytes)
    return PX_SHORT;
  return PX_OK;
}
static uint8_t *address(const px_view *v, unsigned x, unsigned y) {
  if (v->snake && (y & 1))
    x = v->width - 1 - x;
  if (v->format == PX_PAGE)
    y >>= 3;
  else if (v->format == PX_MONO)
    x >>= 3;
  else
    x *= rgb8(v->format) ? 3 : 2;
  return v->data + y * v->stride + x;
}
static unsigned mask(const px_view *v, unsigned x, unsigned y) {
  return v->format == PX_PAGE ? 1u << (y & 7) : 128u >> (x & 7);
}
static uint32_t read_rgb(const px_view *v, unsigned x, unsigned y) {
  const uint8_t *p = address(v, x, y);
  if (v->format <= PX_PAGE)
    return *p & mask(v, x, y) ? 0xffffffu : 0;
  if (rgb8(v->format)) {
    unsigned g = v->format == PX_GRB;
    return (p[g] << 16) | (p[1 - g] << 8) | p[2];
  }
  unsigned l = v->format == PX_565LE, w = (p[l] << 8) | p[1 - l];
  return (((w >> 11) * 255 / 31) << 16) | ((((w >> 5) & 63) * 255 / 63) << 8) |
         ((w & 31) * 255 / 31);
}
static void write_rgb(const px_view *v, unsigned x, unsigned y, uint32_t color,
                      unsigned limit) {
  uint8_t *p = address(v, x, y);
  unsigned r = (color >> 16) & 255, g = (color >> 8) & 255, b = color & 255;
  if (v->format <= PX_PAGE) {
    unsigned bit = mask(v, x, y);
    *p = (77 * r + 150 * g + 29 * b >= 32768) ? (*p | bit) : (*p & ~bit);
  } else if (rgb8(v->format)) {
    unsigned i = v->format == PX_GRB;
    p[i] = r * limit / 255;
    p[1 - i] = g * limit / 255;
    p[2] = b * limit / 255;
  } else {
    unsigned l = v->format == PX_565LE,
             w = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
    p[l] = w >> 8;
    p[1 - l] = w & 255;
  }
}
px_result px_get(const px_view *v, uint16_t x, uint16_t y, uint32_t *rgb) {
  px_result r = px_check(v);
  if (r)
    return r;
  if (!rgb)
    return PX_INVALID;
  if (x >= v->width || y >= v->height)
    return PX_GEOMETRY;
  *rgb = read_rgb(v, x, y);
  return PX_OK;
}
px_result px_put(const px_view *v, uint16_t x, uint16_t y, uint32_t rgb) {
  px_result r = px_check(v);
  if (r)
    return r;
  if (x >= v->width || y >= v->height)
    return PX_GEOMETRY;
  write_rgb(v, x, y, rgb, 255);
  return PX_OK;
}
px_result px_init(px_sink *s, px_kind kind, const px_view *v, uint8_t limit) {
  if (!s)
    return PX_INVALID;
  px_result r = px_check(v);
  if (r)
    return r;
  switch (kind) {
  case PX_OLED:
    if (v->format > PX_PAGE)
      return PX_INVALID;
    break;
  case PX_STRIP:
    if (v->height != 1)
      return PX_GEOMETRY;
  /* fall through */
  case PX_MATRIX:
    if (!rgb8(v->format))
      return PX_INVALID;
    break;
  case PX_LCD:
    if (v->format != PX_565BE && v->format != PX_565LE)
      return PX_INVALID;
    break;
  default:
    return PX_INVALID;
  }
  *s = (px_sink){
      .target = *v, .kind = kind, .limit = limit, .version = PX_VERSION};
  return PX_OK;
}
px_result px_submit(px_sink *s, const px_job *j) {
  if (!s || s->version != PX_VERSION || !j || !j->id ||
      j->id == s->pending.id || j->id == s->active.id)
    return PX_INVALID;
  const px_view *v = &j->source, *d = &s->target;
  px_result r = px_check(v);
  if (r)
    return r;
  if (j->x + v->width > d->width || j->y + v->height > d->height)
    return PX_GEOMETRY;
  uintptr_t a = (uintptr_t)v->data, b = (uintptr_t)d->data;
  if (a < b + d->bytes && b < a + v->bytes)
    return PX_OVERLAP;
  if (s->pending.id) {
    s->replaced = s->pending.id;
    s->skipped++;
  }
  s->pending = *j;
  return PX_OK;
}
px_result px_service(px_sink *s, uint32_t pixels) {
  if (!s || s->version != PX_VERSION || !pixels || pixels > PX_QUANTUM)
    return PX_INVALID;
  if (!s->active.id) {
    if (!s->pending.id)
      return PX_IDLE;
    s->active = s->pending;
    s->pending = (px_job){0};
  }
  const px_job *j = &s->active;
  uint32_t w = j->source.width, n = w * j->source.height;
  unsigned y = s->cursor / w, x = s->cursor - y * w;
  while (pixels-- && s->cursor < n) {
    write_rgb(&s->target, j->x + x, j->y + y, read_rgb(&j->source, x, y),
              s->limit);
    ++s->cursor;
    if (++x == w) {
      x = 0;
      ++y;
    }
  }
  if (s->cursor < n)
    return PX_MORE;
  s->completed++;
  s->last_id = j->id;
  s->cursor = 0;
  s->active = (px_job){0};
  return PX_DONE;
}
void px_cancel(px_sink *s) {
  if (s) {
    s->pending = (px_job){0};
    s->active = (px_job){0};
    s->cursor = 0;
  }
}
