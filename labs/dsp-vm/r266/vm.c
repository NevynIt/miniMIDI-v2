#include "vm.h"
#include "numeric208.h"
_Static_assert(FW_FRAMES == 32 && FW_VERSION == 1 && MM208_VERSION == 1 &&
                   sizeof(word266) == 4,
               "ABI");
// Legacy Fixed16 encoding, with fixed roles for r0, r1..9, r10 and r11.
enum {
  ADD = 2,
  MUL = 4,
  DEC = 14,
  JZ = 16,
  RET = 19,
  READ = 25,
  WRITE = 26,
  COUNT = 49,
  LOAD = 52,
  EMIT = 55,
  FROM7 = 60
};
static error266 syntax(const program266 *p) {
  if (!p || p->size > 32 || p->sample < 2 || p->sample > 24 ||
      p->size <= p->sample || p->size - p->sample > 8 || p->nlit > 4)
    return SIZE266;
  if (p->code[0].op != COUNT || p->code[p->sample].op != READ ||
      p->code[p->size - 2].op != WRITE)
    return FLOW266;
  for (unsigned i = 0; i < p->size; i++) {
    word266 w = p->code[i];
    if (w.c)
      return ARG266;
    if (i == p->sample - 1u || i == p->size - 1u) {
      if (w.op != RET || w.a || w.b)
        return FLOW266;
      continue;
    }
    if (i < p->sample) {
      switch (w.op) {
      case COUNT:
        if (i || w.a || w.b)
          return ARG266;
        break;
      case DEC:
        if (w.a || w.b)
          return ARG266;
        break;
      case JZ:
        if (w.a || w.b <= i || w.b >= p->sample)
          return FLOW266;
        break;
      case LOAD:
        if (w.a != 1 || w.b < 128 || w.b >= 128 + p->nlit)
          return ARG266;
        break;
      case EMIT:
        if (w.b != 1 || w.a < 128 || w.a >= 128 + p->nlit ||
            p->literal[w.a - 128] != 1)
          return ARG266;
        break;
      case FROM7:
        if (w.a != 10 || w.b != 3)
          return ARG266;
        break;
      default:
        return OP266;
      }
    } else {
      switch (w.op) {
      case READ:
        if (i != p->sample || w.a != 11 || w.b)
          return ARG266;
        break;
      case WRITE:
        if (i != p->size - 2u || w.a || w.b != 11)
          return ARG266;
        break;
      case MUL:
      case ADD:
        if (w.a != 11 || (w.b != 10 && w.b != 11))
          return ARG266;
        break;
      default:
        return OP266;
      }
    }
  }
  return PASS266;
}
// Decode only after syntax validation. With no VM state, walk the same path
// without reading inputs. Branches depend exclusively on the count register.
static error266 walk(const program266 *p, unsigned n, vm266 *v,
                     const fw_midi *events, unsigned *steps) {
  unsigned left = n, index = 4, emitted = 0;
  *steps = (p->size - p->sample) * 32;
  for (unsigned pc = 0; pc < p->sample;) {
    word266 w = p->code[pc++];
    (*steps)++;
    switch (w.op) {
    case COUNT:
      break;
    case DEC:
      if (!left)
        return FLOW266;
      left--;
      break;
    case JZ:
      if (!left)
        pc = w.b;
      break;
    case LOAD:
      index = p->literal[w.b - 128];
      if (index >= n)
        return READ266;
      break;
    case FROM7:
      if (index >= n)
        return READ266;
      if (v) {
        // 32768 = 258 * 127 + 2. Exact rounded Fixed16 from7.
        int x = events[index].b;
        v->gain = mm208_sat(x * 258 + (x >= 32) + (x >= 96));
      }
      break;
    case EMIT:
      if (index >= n)
        return READ266;
      if (emitted == 4)
        return FULL266;
      if (v) {
        v->out[emitted].status = events[index].status;
        v->out[emitted].a = events[index].a;
        v->out[emitted].b = events[index].b;
      }
      ++emitted;
      break;
    case RET:
      if (v)
        v->count = emitted;
      return PASS266;
    default:
      return OP266;
    }
  }
  return FLOW266;
}
error266 check266(const program266 *p, bound266 *out) {
  error266 error = syntax(p);
  if (error || !out)
    return error ? error : ARG266;
  bound266 b;
  b.max_steps = 0;
  for (unsigned n = 0; n <= 4; n++) {
    error = walk(p, n, 0, 0, b.steps + n);
    if (error)
      return error;
    if (b.steps[n] > b.max_steps)
      b.max_steps = b.steps[n];
  }
  for (unsigned i = 0; i < 5; i++)
    out->steps[i] = b.steps[i];
  out->max_steps = b.max_steps;
  return PASS266;
}
bool run266(const program266 *p, vm266 *v, const fw_block *b,
            const int16_t *src, int16_t *dst) {
  bound266 plan;
  if (!v || !b || !src || !dst || b->clock.rate != 48000 ||
      b->clock.frames != 32 || b->count > 4 || (b->count && !b->events) ||
      check266(p, &plan))
    return false;
  for (unsigned i = 0; i < b->count; i++) {
    fw_midi m = b->events[i];
    unsigned k = m.status & 240;
    if ((k != 128 && k != 144 && k != 176) || m.a > 127 || m.b > 127)
      return false;
  }
  if (walk(p, b->count, v, b->events, &v->steps))
    return false;
  for (unsigned j = 0; j < 32; j++) {
    int16_t x = src[j];
    for (unsigned i = p->sample + 1; i < p->size - 2u; i++) {
      word266 w = p->code[i];
      int16_t y = w.b == 10 ? v->gain : x;
      x = w.op == ADD ? mm208_add(x, y) : mm208_mul(x, y);
    }
    dst[j] = x;
  }
  return true;
}
