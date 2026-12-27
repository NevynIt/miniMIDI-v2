#include "lights.h"
_Static_assert(PX_VERSION == 1 && MC_VERSION == 1 && MC_EVENTS >= KL_BUDGET,
               "providers");
static const uint32_t palette[] = {
#include "palette.inc"
};
_Static_assert(sizeof palette / sizeof palette[0] == 128, "palette");
uint8_t kl_pitch(uint8_t note) {
  static const uint8_t pitch[] = {5, 9, 13, 17, 21, 33, 37, 41, 45, 49, 53, 57};
  return note < 128 ? pitch[note % 12] : 0;
}
uint8_t kl_drum(uint8_t family) {
  static const uint8_t drum[] = {5, 41, 13, 49, 21, 56, 9, 33};
  return family < 8 ? drum[family] : 0;
}
uint32_t kl_rgb(kl_light light) {
  static const unsigned percent[] = {10, 25, 50, 65, 75, 90, 100};
  if (light.palette >= 128 || light.level > 6)
    return 0;
  uint32_t c = palette[light.palette], k = percent[light.level];
  return ((c >> 16) * k / 100 << 16) | (((c >> 8) & 255) * k / 100 << 8) |
         ((c & 255) * k / 100);
}
static bool valid(unsigned w, unsigned h) {
  return w && h && w <= KL_CAP && h <= KL_CAP && w * h <= KL_CAP;
}
bool kl_linear(kl_view *v, unsigned w, unsigned h, kl_source source,
               unsigned first, bool reverse) {
  if (!v || !valid(w, h) || (unsigned)source > 1 || first > 128 - w * h)
    return false;
  v->width = w;
  v->height = h;
  v->source = source;
  v->reverse = reverse;
  for (unsigned i = 0; i < w * h; i++)
    v->map[i] = first + i;
  return true;
}
bool kl_project(const kl_view *v, const kl_state *state, unsigned phase,
                kl_image *out) {
  if (!v || !state || !out || !valid(v->width, v->height) || v->source > 1 ||
      v->reverse > 1)
    return false;
  unsigned n = v->width * v->height;
  const kl_cell *keys = state->notes[v->source];
  for (unsigned i = 0; i < n; i++) {
    unsigned k = v->map[i];
    if (k == KL_GAP)
      continue;
    if (k >= 128 || keys[k].primary >= 128 || keys[k].secondary >= 128 ||
        keys[k].strength >= 128)
      return false;
  }
  out->width = v->width;
  out->height = v->height;
  for (unsigned i = 0; i < n; i++) {
    unsigned k = v->map[v->reverse ? n - 1 - i : i];
    kl_light light = {0, 0};
    if (k != KL_GAP && keys[k].primary && keys[k].strength) {
      kl_cell c = keys[k];
      light.palette = (phase & 1) && c.secondary ? c.secondary : c.primary;
      light.level = (c.strength - 1u) * 7 / 127;
    }
    out->cells[i] = light;
  }
  return true;
}
static bool legal(const kl_image *image) {
  if (!image || !valid(image->width, image->height))
    return false;
  for (unsigned i = 0; i < image->width * image->height; i++)
    if (image->cells[i].palette >= 128 || image->cells[i].level > 6)
      return false;
  return true;
}
px_result kl_pixels(const kl_image *image, const px_view *target) {
  if (!legal(image))
    return PX_INVALID;
  px_result rc = px_check(target);
  if (rc != PX_OK)
    return rc;
  if (target->width != image->width || target->height != image->height)
    return PX_GEOMETRY;
  for (unsigned y = 0; y < image->height; y++)
    for (unsigned x = 0; x < image->width; x++)
      px_put(target, x, y, kl_rgb(image->cells[y * image->width + x]));
  return PX_OK;
}
// R157/R256 cache convention. A changed image can supersede an unsent one.
void kl_attach(kl_apc *a, mc_session session) {
  a->session = session;
  a->next = 0;
  for (unsigned i = 0; i < KL_LAMPS; i++)
    a->sent[i] = 0xffff;
}
static unsigned note(unsigned i) {
  return i < 40    ? (4 - i / 8) * 8 + i % 8
         : i < 48  ? 64 + i - 40
         : i < 53  ? 82 + i - 48
         : i == 53 ? 91
                   : 93;
}
mc_result kl_feedback(kl_apc *a, mc_link *link, fw_clock clock,
                      const kl_image *pads, uint16_t mono, uint16_t blink) {
  if (!a || !link || !legal(pads) || pads->width != 8 || pads->height != 5 ||
      ((mono | blink) & 0x8000))
    return MC_INVALID;
  if (!a->session.id || !a->session.generation ||
      a->session.id != link->session.id ||
      a->session.generation != link->session.generation)
    return MC_DOWN;
  mc_window w = {.clock = clock};
  uint8_t indexes[KL_BUDGET];
  unsigned next = a->next;
  for (unsigned n = 0; n < KL_LAMPS && w.count < KL_BUDGET; n++) {
    unsigned i = next;
    next = (i + 1) % KL_LAMPS;
    uint8_t status = 0x90, value;
    if (i < 40) {
      kl_light light = pads->cells[i];
      value = light.palette;
      status += value ? light.level : 6;
    } else {
      unsigned bit = 1u << (i - 40);
      value = (blink & bit) ? 2 : (mono & bit) ? 1 : 0;
    }
    if (a->sent[i] == ((status << 8) | value))
      continue;
    indexes[w.count] = i;
    w.event[w.count++] = (mc_event){1, {status, note(i), value}};
  }
  if (!w.count)
    return MC_EMPTY;
  mc_result rc = mc_put_midi(link, a->session, MC_TX, &w);
  if (rc == MC_OK) {
    for (unsigned i = 0; i < w.count; i++) {
      fw_midi m = w.event[i].data;
      a->sent[indexes[i]] = (m.status << 8) | m.b;
    }
    a->next = next;
  }
  return rc;
}
