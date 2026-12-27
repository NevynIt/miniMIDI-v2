#include "lights.h"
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
static uint8_t keys[75], strip[264], grid[208];
static px_view views[] = {{keys, 75, 75, 25, 1, PX_RGB, 0},
                          {strip, 264, 264, 88, 1, PX_RGB, 0},
                          {grid, 208, 26, 8, 8, PX_GRB, 1}};
static kl_state state;
static kl_image image;
static mc_link link;
static kl_apc adapter;
static mc_session session = {42, 1};
static unsigned frame;
static mc_packet leds[8];
static uint32_t count;
void start(void) {
  mc_reset(&link, session);
  kl_attach(&adapter, session);
  frame = count = 0;
}
int show(unsigned stage, unsigned pitch, unsigned reverse, unsigned phase) {
  if (stage > 2 || pitch < 60 || pitch > 71)
    return 0;
  state = (kl_state){0};
  if (stage == 0)
    state.notes[0][pitch] = (kl_cell){kl_pitch(pitch), 0, 127};
  if (stage < 2)
    state.notes[1][pitch + 12] = (kl_cell){kl_pitch(pitch), kl_drum(1), 127};
  for (unsigned i = 0; i < 4; i++) {
    kl_view v;
    if (!kl_linear(&v,
                   i == 0   ? 25
                   : i == 1 ? 88
                            : 8,
                   i < 2    ? 1
                   : i == 2 ? 8
                            : 5,
                   i ? KL_SOUNDING : KL_PHYSICAL,
                   i == 1   ? 21
                   : i == 2 ? 36
                            : 48,
                   i == 1 && reverse) ||
        !kl_project(&v, &state, phase, &image) ||
        (i < 3 && kl_pixels(&image, &views[i]) != PX_OK))
      return 0;
  }
  return 1;
}
unsigned rgb(unsigned value) {
  return value < 128 ? kl_rgb((kl_light){value, 6}) : 0;
}
unsigned color(unsigned i, unsigned n) {
  uint32_t rgb = 0;
  if (i < 3)
    px_get(&views[i], n % views[i].width, n / views[i].width, &rgb);
  return rgb;
}
unsigned refresh(void) {
  fw_clock c;
  count = 0;
  mc_result r =
      kl_feedback(&adapter, &link, (fw_clock){frame, 48000, 32}, &image, 0, 0);
  frame += 32;
  if (r == MC_EMPTY)
    return 0;
  if (r != MC_OK || mc_usb_tx(&link, session, leds, 8, &c, &count) != MC_OK)
    return 99;
  return count;
}
unsigned lamp(unsigned i) {
  if (i >= count)
    return 0;
  mc_packet p = leds[i];
  return ((uint32_t)p.header << 24) | (p.status << 16) | (p.a << 8) | p.b;
}
