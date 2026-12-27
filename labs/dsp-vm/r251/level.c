#include "level.h"
#include "numeric208.h"
_Static_assert(VERSION227 == 1 && MM208_VERSION == 1 && FW_VERSION == 1 &&
                   FW_FRAMES == 32,
               "ABI");
uint32_t pb251(void *ctx, const fw_block *b) {
  level251 *s = ctx;
  if (!s || !b || b->clock.rate != 48000 || b->clock.frames != 32 || b->count ||
      !s->input || !s->output || s->mode < TREM251 || s->mode > COMP251 ||
      (s->mode <= RING251 && !s->carrier) ||
      (s->mode == COMP251 &&
       (!s->attack || !s->release || s->reduction < 0 || s->reduction > 16384)))
    return 0;
  for (unsigned i = 0; i < 32; i++) {
    int16_t x = s->input[i], y;
    switch (s->mode) {
    case TREM251:
      y = mm208_mul(x, ((int)s->carrier[i] + 32768) / 2);
      break;
    case RING251:
      y = mm208_mul(x, s->carrier[i]);
      break;
    case SHAPE251:
      y = curve227(x);
      break;
    case DRIVE251:
      y = mm208_sat(4 * (int)x);
      break;
    default: {
      int mag = x < 0 ? -(int)x : x;
      // Peak-dependent gain reduction with an independent instantaneous
      // ceiling.
      int target = mag > 8192 ? (mag - 8192) * 21846 / 32768 : 0;
      s->reduction = slew227(s->reduction, target, s->attack, s->release);
      int v = x - mm208_product(x, s->reduction);
      y = v > 20000 ? 20000 : v < -20000 ? -20000 : v;
    }
    }
    s->output[i] = y;
  }
  return 32;
}
