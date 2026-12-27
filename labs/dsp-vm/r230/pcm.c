#include "pcm.h"
#include "numeric208.h"
_Static_assert(FW_FRAMES == 32 && FW_VERSION == 1 && MM208_VERSION == 1 &&
                   MM_MEMORY_VERSION == 1,
               "ABI");
int16_t unpack230(const uint8_t *p, unsigned width) {
  const uint8_t *hi = p + (width == 3);
  int32_t x = mm208_signed(hi[0] | ((unsigned)hi[1] << 8));
  return mm208_sat(x + (width == 3 && p[0] >= 128));
}
void pack230(uint8_t *p, unsigned width, int16_t x) {
  if (width == 3)
    *p++ = 0;
  p[0] = (uint8_t)x;
  p[1] = (uint16_t)x >> 8;
}
int16_t linear230(int16_t a, int16_t b, uint16_t f) {
  // Unsigned distance keeps even 65535*65535 plus rounding in 32 bits.
  if (a <= b)
    return (int16_t)(a + (int32_t)(((uint32_t)(b - a) * f + 32768) >> 16));
  return (int16_t)(a - (int32_t)(((uint32_t)(a - b) * f + 32767) >> 16));
}
static int16_t at(const view230 *v, uint32_t index) {
  const uint8_t *p = v->data + index * v->width * v->channels;
  if (v->select == RIGHT230)
    return unpack230(p + v->width, v->width);
  int16_t a = unpack230(p, v->width);
  return v->channels == 1 || v->select == LEFT230
             ? a
             : linear230(a, unpack230(p + v->width, v->width), 32768);
}
uint32_t pb230(void *state, const fw_block *block) {
  stream230 *s = state;
  if (!s || !block || block->count || block->clock.frames != 32 ||
      block->clock.rate != 48000 || !s->out)
    return 0;
  const view230 *v = &s->src;
  if (!v->data || !v->frames || v->frames > UINT32_MAX / 6 ||
      (v->width != 2 && v->width != 3) ||
      (v->channels != 1 && v->channels != 2) || v->select > FOLD230 ||
      (v->channels == 1 && v->select == RIGHT230) ||
      v->bytes < v->frames * v->channels * v->width || s->step < 16384 ||
      s->step > 262144 || s->frac >= ONE230)
    return 0;
  if (s->loop_end ? (s->loop_end > v->frames || s->loop_start >= s->loop_end ||
                     s->pos >= s->loop_end)
                  : (s->loop_start || s->pos > v->frames))
    return 0;
  for (unsigned i = 0; i < 32; i++) {
    if (s->pos == v->frames) {
      s->out[i] = 0;
      continue;
    }
    uint32_t next = s->pos + 1;
    if (next == s->loop_end)
      next = s->loop_start;
    else if (next == v->frames)
      next = s->pos;
    int16_t a = at(v, s->pos);
    s->out[i] = s->frac ? linear230(a, at(v, next), s->frac) : a;
    s->frac += s->step;
    s->pos += s->frac >> 16;
    s->frac &= 65535;
    if (s->loop_end) {
      // At most four single-frame wraps per output.
      for (unsigned j = 0; j < 4 && s->pos >= s->loop_end; j++)
        s->pos -= s->loop_end - s->loop_start;
    } else if (s->pos >= v->frames) {
      s->pos = v->frames;
      s->frac = 0;
    }
  }
  return 32;
}
