#include "bank.h"
#include "numeric208.h"
_Static_assert(PCM230_VERSION == 1 && MM208_VERSION == 1 && FW_FRAMES == 32 &&
                   MM_MEMORY_VERSION == 1,
               "ABI");
static void drop(player247 *p, voice247 *v) {
  v->velocity = 0;
  for (unsigned i = 0; i < VOICES247; i++)
    if (p->voices[i].velocity && p->voices[i].age > v->age)
      p->voices[i].age--;
}
static voice247 *allocate(player247 *p) {
  voice247 *a = p->voices;
  for (unsigned i = 0; i < VOICES247; i++) {
    voice247 *v = p->voices + i;
    if (!v->velocity) {
      a = v;
      break;
    }
    if (v->tail != a->tail ? v->tail : v->age > a->age)
      a = v;
  }
  if (a->velocity) {
    drop(p, a);
    p->steals++;
  }
  for (unsigned i = 0; i < VOICES247; i++)
    if (p->voices[i].velocity)
      p->voices[i].age++;
  return a;
}
static void apply(player247 *p, fw_midi m) {
  if ((m.status & 15) != p->channel)
    return;
  unsigned k = m.status & 240;
  if (k == 192) {
    p->program = m.a;
    p->bank = p->select;
    return;
  }
  if (k == 176) {
    if (m.a == 0)
      p->select = (p->select & 127) | (m.b << 7);
    if (m.a == 32)
      p->select = (p->select & 16256) | m.b;
    if (m.a == 64) {
      p->pedal = m.b >= 64;
      if (!p->pedal)
        for (unsigned i = 0; i < VOICES247; i++)
          if (!p->voices[i].rank)
            p->voices[i].tail = 1;
    }
    return;
  }
  uint16_t *pending = p->pending + m.a;
  if (k == 128 || !m.b) {
    if (!*pending)
      return;
    --*pending;
    for (unsigned i = 0; i < VOICES247; i++) {
      voice247 *v = p->voices + i;
      if (v->velocity && v->key == m.a && v->rank && !--v->rank && !p->pedal)
        v->tail = 1;
    }
    return;
  }
  ++*pending;
  for (unsigned j = 0; j < p->count; j++) {
    const zone247 *z = &p->zones[j].zone;
    if (z->drum != (p->channel == 9) || z->bank != p->bank ||
        z->program != p->program || m.a < z->low || m.a > z->high ||
        m.b < z->soft || m.b > z->hard)
      continue;
    if (!(p->ready >> j & 1)) {
      p->misses++;
      continue;
    }
    voice247 *v = allocate(p);
    v->zone = j;
    v->key = m.a;
    v->velocity = m.b;
    v->rank = *pending;
    v->pos = v->frac = v->age = v->tail = v->level = 0;
    v->step = p->zones[j].step[m.a + 24 - z->root];
  }
}
uint32_t pb247(void *state, const fw_block *b) {
  player247 *p = state;
  if (!p || !p->out || !p->zones || p->count > ZONES247 || p->channel > 15 ||
      !b || b->clock.frames != 32 || b->clock.rate != 48000 ||
      b->count > EVENTS247 || (b->count && !b->events))
    return 0;
  for (unsigned i = 0; i < b->count; i++) {
    fw_midi m = b->events[i];
    unsigned k = m.status & 240;
    if (m.a > 127 || m.b > 127 ||
        (k != 128 && k != 144 && k != 176 && k != 192))
      return 0;
    if (k == 144 && m.b && (m.status & 15) == p->channel &&
        p->pending[m.a] > 65535 - EVENTS247)
      return 0;
  }
  for (unsigned i = 0; i < VOICES247; i++) {
    voice247 *v = p->voices + i;
    if (v->velocity && !(p->ready >> v->zone & 1)) {
      drop(p, v);
      p->misses++;
    }
  }
  for (unsigned i = 0; i < b->count; i++)
    apply(p, b->events[i]);
  int32_t sum[32];
  int16_t tmp[32];
  for (unsigned i = 0; i < 32; i++)
    sum[i] = 0;
  const fw_block audio = {{b->clock.first, 48000, 32}, 0, 0};
  for (unsigned i = 0; i < VOICES247; i++) {
    voice247 *v = p->voices + i;
    if (!v->velocity)
      continue;
    const zone247 *z = &p->zones[v->zone].zone;
    stream230 s = {z->pcm, v->pos, v->frac, v->step, z->begin, z->end, tmp};
    if (!pb230(&s, &audio)) {
      drop(p, v);
      p->misses++;
      continue;
    }
    v->pos = s.pos;
    v->frac = s.frac;
    for (unsigned j = 0; j < 32; j++) {
      if (v->tail) {
        if (v->level)
          v->level--;
      } else if (v->level < 4096)
        v->level = v->level > 4032 ? 4096 : v->level + 64;
      sum[j] += mm208_mul(tmp[j], (int16_t)((v->level * v->velocity) >> 5));
    }
    if (!v->level || s.pos == z->pcm.frames)
      drop(p, v);
  }
  for (unsigned j = 0; j < 32; j++)
    p->out[j] = mm208_sat(sum[j]);
  return 32;
}
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(player247) == 428 && sizeof(voice247) == 24 &&
                   sizeof(prepared247) == 236,
               "Arm layout");
#endif
