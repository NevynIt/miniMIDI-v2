#include "synth.h"
_Static_assert(FW_FRAMES == 32 && FW_VERSION == 1 && MM_MEMORY_VERSION == 1 &&
                   MM208_VERSION == 1,
               "ABI");
const uint32_t p229_wave[256] = {
#include "wave.inc"
};
const uint32_t p229_pitch[128] = {
#include "pitch.inc"
};
void p229_panic(p229 *p) {
  for (unsigned i = 0; i < 6; i++)
    p->state.voices[i].velocity = 0;
  for (unsigned i = 0; i < 128; i++)
    p->state.pending[i] = 0;
  p->state.pedal = 0;
}
void p229_init(p229 *p, p229_tables tables) {
  p->tables = tables;
  p->output = 0;
  p->state.colour = 26;
  p->state.cutoff = 72;
  p229_panic(p);
}
static void event(p229 *p, fw_midi m) {
  p229_state *s = &p->state;
  unsigned key = m.a, b = m.b, kind = m.status & 240;
  p229_voice *v = s->voices;
  if (kind == 176) {
    if (key == 74)
      s->colour = b;
    if (key == 71)
      s->cutoff = b;
    if (key == 64) {
      s->pedal = b >= 64;
      if (!s->pedal)
        for (int i = 0; i < 6; i++)
          if (v[i].velocity && !v[i].position)
            v[i].tail = 1;
    }
    return;
  }
  uint16_t *q = &s->pending[key];
  if (kind == 128 || !b) {
    if (!*q)
      return;
    --*q;
    for (int i = 0; i < 6; i++)
      if (v[i].velocity && v[i].key == key && v[i].position &&
          !--v[i].position && !s->pedal)
        v[i].tail = 1;
    return;
  }
  int a = 0;
  for (int i = 0; i < 6; i++) {
    if (!v[i].velocity) {
      a = i;
      break;
    }
    if (v[i].tail != v[a].tail ? v[i].tail : v[i].age > v[a].age)
      a = i;
  }
  unsigned rank = v[a].velocity ? v[a].age : 6;
  for (int i = 0; i < 6; i++)
    if (v[i].velocity && v[i].age < rank)
      v[i].age++;
  v[a].phase = 0;
  v[a].step = p->tables.pitch[key];
  v[a].level = 0;
  v[a].filter = 0;
  v[a].position = ++*q;
  v[a].key = key;
  v[a].velocity = b;
  v[a].age = 0;
  v[a].tail = 0;
}
uint32_t p229_pb(void *ptr, const fw_block *b) {
  p229 *p = ptr;
  if (!p || !p->output || !p->tables.pitch || !p->tables.wave || !b ||
      b->clock.frames != 32 || b->clock.rate != 48000 || b->count > 4 ||
      (b->count && !b->events))
    return 0;
  for (unsigned j = 0; j < b->count; j++) {
    fw_midi m = b->events[j];
    unsigned k = m.status & 240;
    if (m.a > 127 || m.b > 127 || (k != 128 && k != 144 && k != 176))
      return 0;
    if (k == 144 && m.b && p->state.pending[m.a] > 65535 - 4)
      return 0;
  }
  for (unsigned j = 0; j < b->count; j++)
    event(p, b->events[j]);
  int16_t depth = p->state.colour * 128;
  unsigned amount = 512 + p->state.cutoff * 254;
  for (unsigned j = 0; j < 32; j++) {
    int32_t sum = 0;
    for (unsigned i = 0; i < 6; i++) {
      p229_voice *v = &p->state.voices[i];
      if (!v->velocity)
        continue;
      v->level = p229_env(v->level, !v->tail);
      if (!v->level) {
        v->velocity = 0;
        for (unsigned k = 0; k < 6; k++)
          if (p->state.voices[k].velocity && p->state.voices[k].age > v->age)
            p->state.voices[k].age--;
        continue;
      }
      int16_t x = p229_osc(&v->phase, v->step, p->tables.wave, depth);
      v->filter = p229_pole(v->filter, x, amount);
      sum += mm208_mul(v->filter, (int16_t)((v->level * v->velocity) >> 6));
    }
    p->output[j] = mm208_sat(sum);
  }
  return 32;
}
