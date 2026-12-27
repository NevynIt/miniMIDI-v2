#include "kit.h"
_Static_assert(PCM230_VERSION == 1 && FW_FRAMES == 32 && MM208_VERSION == 1 &&
                   P229_EVENTS == 4,
               "ABI");
static uint32_t next(uint32_t x) {
  x ^= x << 13;
  x ^= x >> 17;
  return x ^ (x << 5);
}
void reset248(kit248 *k, uint32_t seed) {
  k->seed = seed ? seed : 1;
  k->cuts = k->misses = 0;
  for (unsigned i = 0; i < 4; i++)
    k->hit[i].velocity = 0;
}
static void cut(kit248 *k, unsigned slot) {
  if (k->hit[slot].velocity) {
    k->cuts++;
    k->hit[slot].velocity = 0;
  }
}
static void start(kit248 *k, fw_midi m) {
  if (m.status != 0x99 || !m.b)
    return;
  unsigned lane;
  if (m.a == 35 || m.a == 36)
    lane = KICK248;
  else if (m.a == 38 || m.a == 40)
    lane = SNARE248;
  else if (m.a == 42 || m.a == 44)
    lane = CLOSED248;
  else if (m.a == 46)
    lane = OPEN248;
  else
    return;
  cut(k, lane);
  if (k->choke && lane >= 2)
    cut(k, lane ^ 1);
  hit248 *v = k->hit + lane;
  v->phase = 0;
  v->step = 13421773;
  v->level = 32767;
  v->last = 0;
  if (lane >= 2) {
    k->seed = next(k->seed);
    v->noise = k->seed;
  }
  v->velocity = m.b;
}
static int16_t synth(kit248 *k, unsigned lane, hit248 *v) {
  int16_t x;
  if (lane == KICK248) {
    v->step -= (v->step - 4473924u) >> 10;
    x = p229_osc(&v->phase, v->step, k->wave, v->level >> 3);
  } else {
    v->noise = next(v->noise);
    int16_t n = mm208_signed(v->noise);
    x = (int16_t)(((int)n - v->last) / 2);
    v->last = n;
  }
  unsigned loss = lane == CLOSED248 ? 11 : lane == OPEN248 ? 1 : 2;
  int16_t y = mm208_mul(x, v->level);
  if (v->level <= loss) {
    v->level = 0;
    v->velocity = 0;
  } else
    v->level -= loss;
  return y;
}
uint32_t pb248(void *ctx, const fw_block *b) {
  kit248 *k = ctx;
  if (!k || !b || !k->wave || !k->seed || !k->out || k->choke > 1 ||
      b->clock.frames != 32 || b->clock.rate != 48000 || b->count > 4 ||
      (b->count && !b->events))
    return 0;
  for (unsigned i = 0; i < 4; i++)
    if (k->trim[i] > 100)
      return 0;
  for (unsigned i = 0; i < b->count; i++) {
    fw_midi m = b->events[i];
    if ((m.status & 224) != 128 || m.a > 127 || m.b > 127)
      return 0;
  }
  for (unsigned i = 0; i < b->count; i++)
    start(k, b->events[i]);
  int32_t sum[32];
  int16_t sample[32];
  for (unsigned j = 0; j < 32; j++)
    sum[j] = 0;
  for (unsigned i = 0; i < 4; i++) {
    hit248 *v = k->hit + i;
    if (!v->velocity)
      continue;
    int16_t gain = v->velocity * k->trim[i];
    if (i == SNARE248) {
      stream230 s = {k->snare, v->phase, 0, ONE230, 0, 0, sample};
      const fw_block audio = {{b->clock.first, 48000, 32}, 0, 0};
      if (!pb230(&s, &audio)) {
        v->velocity = 0;
        k->misses++;
        continue;
      }
      v->phase = s.pos;
      if (v->phase == k->snare.frames)
        v->velocity = 0;
    }
    for (unsigned j = 0; j < 32; j++) {
      int16_t x = i == SNARE248 ? sample[j] : v->velocity ? synth(k, i, v) : 0;
      sum[j] += mm208_mul(x, gain);
    }
  }
  for (unsigned j = 0; j < 32; j++)
    k->out[j] = mm208_sat(sum[j]);
  return 32;
}
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(kit248) == 124, "Arm layout");
#endif
