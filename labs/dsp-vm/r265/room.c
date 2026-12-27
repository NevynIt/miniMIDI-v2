#include "room.h"
#include "numeric208.h"
_Static_assert(VERSION250 == 1 && MM208_VERSION == 1 && FW_FRAMES == 32 &&
                   CELLS265 == 16 + (7092 + 31) / 32,
               "ABI");
bool prepare265(room265 *r, mm_arena *a) {
  if (!r || !a || a->used > a->capacity || a->capacity - a->used < CELLS265)
    return false;
  if (!bind250(&r->pre, a, 16))
    return false;
  r->lines = mm_reserve(a, CELLS265 - 16);
  r->pre.wet = 32768;
  r->pre.feedback = 0;
  r->pre.taps.base = 240u << 16;
  r->pre.taps.depth = 0;
  r->pre.taps.step = 0;
  r->pre.taps.mode = ECHO250;
  for (unsigned i = 0; i < 6; i++)
    r->cursor[i] = 0;
  for (unsigned i = 0; i < 4; i++)
    r->damp[i] = 0;
  return true;
}
// R196 room delays packed into one private span of R207 cells.
static int16_t *advance(room265 *r, unsigned lane, unsigned start,
                        unsigned length) {
  unsigned n = start + r->cursor[lane];
  if (++r->cursor[lane] == length)
    r->cursor[lane] = 0;
  return &r->lines[n >> 5].pcm[n & 31];
}
static int diffuse(int16_t *p, int x) {
  int y = *p - x / 2;
  *p = mm208_sat(x + y / 2);
  return y;
}
uint32_t pb265(void *ctx, const fw_block *b) {
  room265 *r = ctx;
  if (!r || !r->out || !r->lines || !b || b->clock.rate != 48000 ||
      b->clock.frames != 32 || b->count || r->decay > 30000 || r->mute > 1)
    return 0;
  int16_t wet[32];
  for (unsigned j = 0; j < 32; j++)
    wet[j] = mm208_add(r->send[0] ? r->send[0][j] : 0,
                       r->send[1] ? r->send[1][j] : 0);
  r->pre.input = wet;
  r->pre.output = wet;
  unsigned result = pb250(&r->pre, b);
  r->pre.input = 0;
  r->pre.output = 0;
  if (result != 32)
    return 0;
  static const uint16_t lengths[4] = {1301, 1559, 1747, 1999};
  for (unsigned j = 0; j < 32; j++) {
    int sum = 0;
    unsigned offset = 0;
    for (unsigned i = 0; i < 4; i++) {
      int16_t *p = advance(r, i, offset, lengths[i]);
      offset += lengths[i];
      int y = *p;
      int damp = (3 * y + r->damp[i]) / 4;
      r->damp[i] = damp;
      *p = mm208_sat(wet[j] + damp * r->decay / 32768);
      sum += y;
    }
    int x = diffuse(advance(r, 4, 6606, 337), sum / 4);
    int y = diffuse(advance(r, 5, 6943, 149), x);
    r->out[j] = r->mute ? 0 : mm208_sat(y);
  }
  return 32;
}
