#include "history.h"
_Static_assert(sizeof(p07_row) * 4 == sizeof(mm_cell), "cell layout");
static unsigned char *slot(const p07_history *h, uint64_t serial) {
  unsigned i = serial % P07_ROWS;
  return (unsigned char *)&h->cells[i / 4] + (i % 4) * sizeof(p07_row);
}
bool p07_init(p07_history *h, mm_arena *a) {
  if (!h || !a) return false;
  mm_cell *cells = mm_reserve(a, P07_CELLS);
  if (!cells) return false;
  *h = (p07_history){.cells = cells};
  return true;
}
static void observe(p07_state *s, p07_row r) {
  p07_midi m = r.midi;
  unsigned kind = m.status >> 4, ch = m.status & 15, bit = 1u << ch;
  uint16_t *pedal = &s->pedal[m.source];
  if (kind == 12) s->program[m.source][ch] = m.a + 1;
  if (kind == 9 && m.b) {
    if (s->count == P07_KEYS)
      s->unknown = 1;
    else
      s->keys[s->count++] = r;
    return;
  }
  bool up = kind == 11 && m.a == 64 && m.b < 64;
  if (kind == 11 && m.a == 64 && m.b >= 64) *pedal |= bit;
  if (up) *pedal &= ~bit;
  bool off = kind == 8 || (kind == 9 && !m.b);
  if (!up && !off) return;
  unsigned n = 0;
  for (unsigned i = 0; i < s->count; i++) {
    p07_row k = s->keys[i];
    if (k.midi.source == m.source && (k.midi.status & 15) == ch) {
      if (up && k.sustained) continue;
      if (off && !k.sustained && k.midi.a == m.a) {
        off = false;
        if (!(*pedal & bit)) continue;
        k.sustained = 1;
      }
    }
    s->keys[n++] = k;
  }
  s->count = n;
}
int p07_capture(p07_history *h, const p05_view *v, const p07_input *in, unsigned n) {
  if (!h || !h->cells || !v || n > P07_BATCH || (n && !in)) return P07_BAD;
  const fw_clock *b = &v->time.block;
  if (h->rate && (h->epoch != v->time.epoch || h->next != b->first || h->rate != b->rate))
    return P07_BAD;
  for (unsigned i = 0; i < n; i++) {
    p07_midi m = in[i].midi;
    if (in[i].offset >= FW_FRAMES || (i && in[i - 1].offset > in[i].offset) ||
        m.source >= P07_SOURCES || m.status < 128 || m.status >= 240 || m.a > 127 || m.b > 127)
      return P07_BAD;
  }
  h->epoch = v->time.epoch;
  h->next = b->first + FW_FRAMES;
  h->rate = b->rate;
  unsigned i = 0;
  for (unsigned k = 0; k < FW_FRAMES; k++) {
    const p05_point *p = &v->at[k];
    uint64_t f = b->first + k;
    /* STOP can land on the first frame after a complete bar. Count
      that cut once, before observing any input at the parked frame. */
    if (p->running || (h->running && p->crossed && p->phase == h->phase + p->crossed)) {
      bool meter = p->numerator != h->num || p->denominator != h->den;
      bool reset = !h->running || !p->crossed || p->phase != h->phase + p->crossed ||
                   (meter && p->crossed < h->boundary);
      /* Remaining scaled ticks prevent overflow near the phase limit. */
      if (!reset && h->boundary > p->crossed)
        h->boundary -= p->crossed;
      else {
        uint64_t span = (uint64_t)(4 * P05_QUARTER / p->denominator) * p->numerator * b->rate;
        if (reset) {
          h->count = 0;
          uint64_t rem = p->phase % span;
          h->boundary = rem ? span - rem : 0;
        }
        if (!reset || !h->boundary) {
          p07_mark *cut = &h->cuts[h->head];
          cut->frame = f;
          cut->serial = h->written;
          cut->opening = h->live;
          h->head = (h->head + 1) % 9;
          if (h->count < 9) h->count++;
          h->boundary = reset ? span : span - (p->crossed - h->boundary);
        }
        h->num = p->numerator;
        h->den = p->denominator;
      }
      h->phase = p->phase;
    }
    h->running = p->running;
    while (i < n && in[i].offset == k) {
      p07_row row = {f, in[i++].midi, 0};
      __builtin_memcpy(slot(h, h->written++), &row, sizeof row);
      observe(&h->live, row);
    }
  }
  return P07_OK;
}
int p07_keep(const p07_history *h, p07_take *t) {
  if (!h || !h->cells || !t) return P07_BAD;
  if (h->count < 9) return P07_SHORT;
  const p07_mark *a = &h->cuts[h->head], *z = &h->cuts[(h->head + 8) % 9];
  if (h->written - a->serial > P07_ROWS) return P07_LOST;
  if (a->opening.unknown) return P07_UNKNOWN;
  t->epoch = h->epoch;
  t->rate = h->rate;
  t->start = a->frame;
  t->opening = a->opening;
  for (unsigned i = 0; i <= 8; i++)
    t->bar[i] = h->cuts[(h->head + i) % 9].frame - t->start;
  t->count = z->serial - a->serial;
  for (unsigned i = 0; i < t->count; i++) {
    __builtin_memcpy(&t->rows[i], slot(h, a->serial + i), sizeof(p07_row));
    t->rows[i].frame -= t->start;
  }
  return P07_OK;
}
